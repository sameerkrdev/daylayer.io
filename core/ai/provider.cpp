// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/provider.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>
#include <bit>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxLine = 4'000'000; // Bytes; no server sends a piece that long.
constexpr qsizetype kMaxError = 300;

// Ollama cuts what does not fit without a word, and its own default is small. About three
// characters are a token; there is room for the answer too.
int contextSize(const QList<AiMessage>& messages) {
    constexpr qsizetype kAnswer = 2048;
    constexpr qsizetype kLeast = 8192;
    constexpr qsizetype kMost = 65536;
    qsizetype characters = 0;
    for (const AiMessage& message : messages) {
        characters += message.text.size();
    }
    const auto tokens = static_cast<quint64>((characters / 3) + kAnswer);
    return static_cast<int>(
        std::clamp(static_cast<qsizetype>(std::bit_ceil(tokens)), kLeast, kMost));
}

// Claude's command line takes one text, so that a conversation is written out in it.
QByteArray claudePrompt(const QList<AiMessage>& messages) {
    if (messages.size() == 1) {
        return messages.constFirst().text.toUtf8();
    }
    QString instructions;
    QString conversation;
    for (const AiMessage& message : messages) {
        if (message.role == u"system") {
            instructions += message.text + u'\n';
        } else {
            conversation += u"<%1>\n%2\n</%1>\n"_s.arg(message.role, message.text);
        }
    }
    QString prompt;
    if (!instructions.isEmpty()) {
        prompt = u"<instructions>\n%1</instructions>\n\n"_s.arg(instructions);
    }
    return (prompt + u"The conversation so far:\n\n"_s + conversation +
            u"\nWrite the assistant's next message. Answer with that message only."_s)
        .toUtf8();
}

QString errorOf(const QJsonValue& error) {
    const QString text =
        error.isObject() ? error.toObject().value(u"message"_s).toString() : error.toString();
    return text.simplified().left(kMaxError);
}

} // namespace

bool isLoopback(const QUrl& url) {
    static const QRegularExpression kLoopback(uR"(^127\.\d+\.\d+\.\d+$)"_s);
    const QString host = url.host();
    return host == u"localhost" || host == u"::1" || kLoopback.match(host).hasMatch();
}

bool isAllowedAddress(const QString& address) {
    const QUrl url(address, QUrl::StrictMode);
    return url.isValid() && !url.host().isEmpty() && url.userInfo().isEmpty() && !url.hasQuery() &&
           !url.hasFragment() &&
           (url.scheme() == u"https" || (url.scheme() == u"http" && isLoopback(url)));
}

QString serverOf(const QString& address) {
    return QUrl(address).toString(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment |
                                  QUrl::RemoveUserInfo);
}

QUrl aiUrl(const AiProvider& provider, const QString& path) {
    QString address = provider.address;
    while (address.endsWith(u'/')) {
        address.chop(1);
    }
    return {address + u'/' + path};
}

bool isOllamaCloud(const QString& model) {
    return model.endsWith(u"-cloud") || model.endsWith(u":cloud");
}

bool isModelName(const QString& model) {
    static const QRegularExpression kName(uR"(^[A-Za-z0-9][A-Za-z0-9._:/@\[\]-]*$)"_s);
    return kName.match(model).hasMatch();
}

bool isVariableName(const QString& name) {
    static const QRegularExpression kName(u"^[A-Za-z_][A-Za-z0-9_]*$"_s);
    return kName.match(name).hasMatch();
}

QByteArray aiRequest(AiApi api, const QString& model, const QList<AiMessage>& messages) {
    if (api == AiApi::Claude) {
        return claudePrompt(messages);
    }
    QJsonArray list;
    for (const AiMessage& message : messages) {
        list.append(QJsonObject{{u"role"_s, message.role}, {u"content"_s, message.text}});
    }
    QJsonObject root{{u"model"_s, model}, {u"messages"_s, list}, {u"stream"_s, true}};
    if (api == AiApi::Ollama) {
        root.insert(u"options"_s, QJsonObject{{u"num_ctx"_s, contextSize(messages)}});
    }
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

QStringList aiModels(AiApi api, const QByteArray& reply) {
    const QJsonObject root = QJsonDocument::fromJson(reply).object();
    const bool ollama = api == AiApi::Ollama;
    QStringList models;
    const QJsonArray list = root.value(ollama ? u"models"_s : u"data"_s).toArray();
    for (const QJsonValue entry : list) {
        const QString name = entry.toObject().value(ollama ? u"name"_s : u"id"_s).toString();
        if (isModelName(name)) {
            models.append(name);
        }
    }
    if (!ollama) {
        models.sort(Qt::CaseInsensitive); // Ollama's are the last used first.
    }
    return models;
}

QString aiErrorText(const QByteArray& reply) {
    const QJsonDocument document = QJsonDocument::fromJson(reply);
    const QJsonObject root =
        document.isArray() ? document.array().at(0).toObject() : document.object();
    const QString text = errorOf(root.value(u"error"_s));
    return text.isEmpty()
               ? errorOf(root.value(root.contains(u"detail"_s) ? u"detail"_s : u"message"_s))
               : text;
}

QString AiStream::feed(const QByteArray& bytes) {
    m_rest += bytes;
    QString text;
    qsizetype start = 0;
    for (qsizetype end = m_rest.indexOf('\n'); end >= 0; end = m_rest.indexOf('\n', start)) {
        text += readLine(m_rest.sliced(start, end - start).trimmed());
        start = end + 1;
    }
    m_rest.remove(0, start);
    if (m_rest.size() > kMaxLine) {
        m_rest.clear();
        m_error = u"The answer could not be read."_s;
    }
    return text;
}

QString AiStream::readLine(QByteArray line) {
    if (m_api == AiApi::OpenAi) {
        // Server-sent events. Lines without "data:" are comments and event names, and a bare
        // JSON object is an error that came in place of the events.
        if (line.startsWith("data:")) {
            line = line.sliced(5).trimmed();
        } else if (!line.startsWith('{')) {
            return {};
        }
        if (line == "[DONE]") {
            m_done = true;
            return {};
        }
    }
    const QJsonObject root = QJsonDocument::fromJson(line).object();
    if (root.contains(u"error"_s) && m_api != AiApi::Claude) {
        m_error = aiErrorText(line);
        return {};
    }
    switch (m_api) {
    case AiApi::Ollama:
        if (root.value(u"done"_s).toBool()) {
            m_done = true;
            m_tooLong = root.value(u"done_reason"_s) == u"length"_s;
        }
        return root.value(u"message"_s).toObject().value(u"content"_s).toString();
    case AiApi::OpenAi: {
        const QJsonObject choice = root.value(u"choices"_s).toArray().at(0).toObject();
        if (const QString reason = choice.value(u"finish_reason"_s).toString(); !reason.isEmpty()) {
            m_done = true; // Not every server ends with [DONE].
            m_tooLong = reason == u"length";
        }
        return choice.value(u"delta"_s).toObject().value(u"content"_s).toString();
    }
    case AiApi::Claude:
        break;
    }
    const QString type = root.value(u"type"_s).toString();
    if (type == u"result") {
        m_done = true;
        if (root.value(u"is_error"_s).toBool()) {
            m_error = root.value(u"result"_s).toString().simplified().left(kMaxError);
            if (m_error.isEmpty()) {
                m_error = root.value(u"subtype"_s).toString();
            }
        }
        return {};
    }
    const QJsonObject event = root.value(u"event"_s).toObject();
    if (type == u"stream_event" && event.value(u"type"_s) == u"content_block_delta"_s) {
        return event.value(u"delta"_s).toObject().value(u"text"_s).toString();
    }
    return {};
}

} // namespace daylayer::core
