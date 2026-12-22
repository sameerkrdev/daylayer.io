// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/provider.h"

#include "core/ai/attachment.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QVersionNumber>

#include <algorithm>
#include <bit>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxLine = 4'000'000; // Bytes; no server sends a piece that long.
constexpr qsizetype kMaxError = 300;

constexpr int kAnswerTokens = 2048;  // Room for the answer.
constexpr int kPictureTokens = 1500; // About what a picture of kMostSide (app/ai) takes.
constexpr int kOllamaLeast = 8192;
constexpr int kOllamaMost = 65536; // More takes more memory than most computers have.

// Ollama cuts what does not fit without a word, and its own default is small.
int contextSize(const QList<AiMessage>& messages, int room) {
    const auto tokens = static_cast<quint64>(aiTokens(messages) + kAnswerTokens);
    const auto wanted = static_cast<qsizetype>(std::bit_ceil(tokens));
    return static_cast<int>(
        std::clamp(wanted, qsizetype{std::min(kOllamaLeast, room)}, qsizetype{room}));
}

// Ollama takes a level only for the models made for it, and yes or no for the others.
bool takesLevels(const QString& model) {
    return model.contains(u"gpt-oss");
}

double temperatureOf(const QString& creativity) {
    if (creativity == u"none") {
        return 0;
    }
    if (creativity == u"low") {
        return 0.3;
    }
    return creativity == u"medium" ? 0.7 : 1;
}

QString base64(const QByteArray& data) {
    return QString::fromLatin1(data.toBase64());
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
            conversation +=
                u'<' + message.role + u">\n"_s + message.text + u"\n</"_s + message.role + u">\n"_s;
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

// The same with the pictures, each named by its number, as a message for --input-format
// stream-json.
QByteArray claudeMessage(QList<AiMessage> messages) {
    QJsonArray content;
    qsizetype number = 0;
    for (AiMessage& message : messages) {
        QString names;
        for (const QByteArray& picture : std::as_const(message.pictures)) {
            const QString name = u"[picture %1]"_s.arg(++number);
            names += name + u'\n';
            content.append(QJsonObject{{u"type"_s, u"text"_s}, {u"text"_s, name}});
            content.append(
                QJsonObject{{u"type"_s, u"image"_s},
                            {u"source"_s, QJsonObject{{u"type"_s, u"base64"_s},
                                                      {u"media_type"_s, pictureType(picture)},
                                                      {u"data"_s, base64(picture)}}}});
        }
        message.text.prepend(names);
    }
    content.append(QJsonObject{{u"type"_s, u"text"_s},
                               {u"text"_s, QString::fromUtf8(claudePrompt(messages))}});
    return QJsonDocument(QJsonObject{{u"type"_s, u"user"_s},
                                     {u"message"_s, QJsonObject{{u"role"_s, u"user"_s},
                                                                {u"content"_s, content}}}})
               .toJson(QJsonDocument::Compact) +
           '\n';
}

QJsonObject messageFor(AiApi api, const AiMessage& message) {
    QJsonObject json{{u"role"_s, message.role}, {u"content"_s, message.text}};
    if (message.pictures.isEmpty()) {
        return json;
    }
    if (api == AiApi::Ollama) {
        QJsonArray pictures;
        for (const QByteArray& picture : message.pictures) {
            pictures.append(base64(picture));
        }
        json.insert(u"images"_s, pictures);
        return json;
    }
    QJsonArray parts{QJsonObject{{u"type"_s, u"text"_s}, {u"text"_s, message.text}}};
    for (const QByteArray& picture : message.pictures) {
        const QString url = u"data:"_s + pictureType(picture) + u";base64,"_s + base64(picture);
        parts.append(QJsonObject{{u"type"_s, u"image_url"_s},
                                 {u"image_url"_s, QJsonObject{{u"url"_s, url}}}});
    }
    json.insert(u"content"_s, parts);
    return json;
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

bool isOldClaude(const QString& said) {
    static const QRegularExpression kVersion(uR"(\b\d+\.\d+\.\d+)"_s);
    const QRegularExpressionMatch match = kVersion.match(said);
    return match.hasMatch() &&
           QVersionNumber::fromString(match.captured()) < QVersionNumber::fromString(kOldestClaude);
}

QString npmPrefixIn(const QByteArray& npmrc, const QString& home) {
    static const QRegularExpression kPrefix(uR"(^[ \t]*prefix[ \t]*=[ \t]*"?([^"\r\n]*))"_s,
                                            QRegularExpression::MultilineOption);
    QString prefix = kPrefix.match(QString::fromUtf8(npmrc)).captured(1).trimmed();
    if (prefix.startsWith(u"~/")) {
        prefix.replace(0, 1, home);
    }
    return prefix.replace(u"${HOME}"_s, home);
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

QByteArray aiRequest(AiApi api, const QString& model, const QList<AiMessage>& messages,
                     const AiOptions& options) {
    if (api == AiApi::Claude) {
        return hasPictures(messages) ? claudeMessage(messages) : claudePrompt(messages);
    }
    QJsonArray list;
    for (const AiMessage& message : messages) {
        QJsonObject entry = messageFor(api, message);
        addCalls(entry, message.calls, api == AiApi::Ollama);
        if (message.role == u"tool") {
            entry.insert(api == AiApi::Ollama ? u"tool_name"_s : u"name"_s, message.tool);
            entry.insert(u"tool_call_id"_s, message.callId);
        }
        list.append(entry);
    }
    QJsonObject root{{u"model"_s, model}, {u"messages"_s, list}, {u"stream"_s, true}};
    // An effort that this model has no choice of was set for another one.
    const bool effort = aiEfforts(api, model, options.model).contains(options.effort);
    if (api == AiApi::Ollama) {
        QJsonObject how{{u"num_ctx"_s, contextSize(messages, aiRoom(api, options.model))}};
        if (!options.creativity.isEmpty()) {
            how.insert(u"temperature"_s, temperatureOf(options.creativity));
        }
        root.insert(u"options"_s, how);
        if (effort) {
            root.insert(u"think"_s, takesLevels(model) ? QJsonValue(options.effort)
                                                       : QJsonValue(options.effort != u"none"));
        }
        return QJsonDocument(root).toJson(QJsonDocument::Compact);
    }
    if (!options.creativity.isEmpty()) {
        root.insert(u"temperature"_s, temperatureOf(options.creativity));
    }
    if (effort) {
        root.insert(u"reasoning_effort"_s, options.effort);
    }
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

bool hasPictures(const QList<AiMessage>& messages) {
    return std::ranges::any_of(
        messages, [](const AiMessage& message) { return !message.pictures.isEmpty(); });
}

QStringList aiEfforts(AiApi api, const QString& model, const AiModelInfo& info) {
    const QStringList levels{u"low"_s, u"medium"_s, u"high"_s};
    if (api == AiApi::Ollama && !takesLevels(model)) {
        return info.thinks.value_or(false) ? QStringList{u"none"_s, u"high"_s} : QStringList();
    }
    return info.thinks.value_or(true) ? levels : QStringList();
}

qsizetype aiTokens(const QList<AiMessage>& messages) {
    qsizetype tokens = 0;
    for (const AiMessage& message : messages) {
        tokens += (message.text.size() / 3) + (message.pictures.size() * kPictureTokens);
    }
    return tokens;
}

int aiRoom(AiApi api, const AiModelInfo& info) {
    // shortcut: a guess for services that do not say; "Summarise the earlier messages" in the chat
    // is there for a model that has less.
    constexpr int kUnknown = 128'000;
    constexpr int kClaude = 180'000;
    if (api == AiApi::Ollama) {
        return info.context > 0 ? std::min(info.context, kOllamaMost) : kOllamaMost;
    }
    if (info.context > 0) {
        return info.context;
    }
    return api == AiApi::Claude ? kClaude : kUnknown;
}

QString providerProblem(const AiProvider& provider) {
    if (provider.api != AiApi::OpenAi) {
        return {};
    }
    if (!isAllowedAddress(provider.address)) {
        return u"address"_s;
    }
    return provider.keyVariable.isEmpty() || isVariableName(provider.keyVariable) ? QString()
                                                                                  : u"variable"_s;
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
        m_calls.addOllama(root.value(u"message"_s).toObject().value(u"tool_calls"_s).toArray());
        return root.value(u"message"_s).toObject().value(u"content"_s).toString();
    case AiApi::OpenAi: {
        const QJsonObject choice = root.value(u"choices"_s).toArray().at(0).toObject();
        if (const QString reason = choice.value(u"finish_reason"_s).toString(); !reason.isEmpty()) {
            m_done = true; // Not every server ends with [DONE].
            m_tooLong = reason == u"length";
        }
        m_calls.addOpenAi(choice.value(u"delta"_s).toObject().value(u"tool_calls"_s).toArray());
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
