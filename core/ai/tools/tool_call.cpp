// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/tools/tool_call.h"

#include <QJsonDocument>

#include <algorithm>
#include <bit>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxCalls = 32;
constexpr qsizetype kMaxArguments = 200'000; // Characters.

} // namespace

void ToolCallReader::addOpenAi(const QJsonArray& pieces) {
    for (const QJsonValue value : pieces) {
        const QJsonObject piece = value.toObject();
        const QJsonObject function = piece.value(u"function"_s).toObject();
        const QString id = piece.value(u"id"_s).toString();
        // Without an index, a piece belongs to the last call. Some servers give all calls the
        // same index; a new id starts a new one.
        const int index =
            piece.value(u"index"_s).toInt(m_parts.isEmpty() ? 0 : m_parts.constLast().index);
        Part* part = nullptr;
        for (Part& entry : m_parts) {
            if (entry.index == index) {
                part = &entry; // The last one.
            }
        }
        if (part == nullptr || (!id.isEmpty() && !part->id.isEmpty() && part->id != id)) {
            if (m_parts.size() >= kMaxCalls) {
                return;
            }
            m_parts.append({.index = index, .id = {}, .name = {}, .arguments = {}, .extra = {}});
            part = &m_parts.last();
        }
        if (!id.isEmpty()) {
            part->id = id;
        }
        if (part->name.isEmpty()) {
            part->name = function.value(u"name"_s).toString();
        }
        const QString more = function.value(u"arguments"_s).toString();
        if (part->arguments.size() + more.size() <= kMaxArguments) {
            part->arguments += more;
        }
        if (piece.contains(u"extra_content"_s)) {
            part->extra = piece.value(u"extra_content"_s).toObject();
        }
    }
}

void ToolCallReader::addOllama(const QJsonArray& calls) {
    for (const QJsonValue value : calls) {
        const QJsonObject function = value.toObject().value(u"function"_s).toObject();
        const QString arguments =
            QString::fromUtf8(QJsonDocument(function.value(u"arguments"_s).toObject())
                                  .toJson(QJsonDocument::Compact));
        if (m_parts.size() < kMaxCalls && arguments.size() <= kMaxArguments) {
            m_parts.append({.index = static_cast<int>(m_parts.size()),
                            .id = value.toObject().value(u"id"_s).toString(),
                            .name = function.value(u"name"_s).toString(),
                            .arguments = arguments,
                            .extra = {}});
        }
    }
}

QList<AiToolCall> ToolCallReader::calls() const {
    QList<AiToolCall> result;
    for (const Part& part : m_parts) {
        if (part.name.isEmpty()) {
            continue;
        }
        const QJsonDocument arguments = QJsonDocument::fromJson(part.arguments.toUtf8());
        // A tool without arguments may come with an empty text.
        result.append({.id = part.id,
                       .name = part.name,
                       .arguments = arguments.object(),
                       .broken = !arguments.isObject() && !part.arguments.trimmed().isEmpty(),
                       .extra = part.extra});
    }
    return result;
}

void addCalls(QJsonObject& message, const QList<AiToolCall>& calls, bool ollama) {
    QJsonArray list;
    for (const AiToolCall& call : calls) {
        QJsonObject function{{u"name"_s, call.name}};
        if (ollama) {
            function.insert(u"arguments"_s, call.arguments);
        } else {
            function.insert(
                u"arguments"_s,
                QString::fromUtf8(QJsonDocument(call.arguments).toJson(QJsonDocument::Compact)));
        }
        QJsonObject entry{{u"type"_s, u"function"_s}, {u"function"_s, function}};
        if (!call.id.isEmpty()) {
            entry.insert(u"id"_s, call.id);
        }
        if (!call.extra.isEmpty()) {
            entry.insert(u"extra_content"_s, call.extra);
        }
        list.append(entry);
    }
    if (!list.isEmpty()) {
        message.insert(u"tool_calls"_s, list);
    }
}

QByteArray withTools(const QByteArray& request, const QJsonArray& tools, bool more) {
    if (tools.isEmpty()) {
        return request;
    }
    QJsonObject root = QJsonDocument::fromJson(request).object();
    root.insert(u"tools"_s, tools);
    QJsonObject options = root.value(u"options"_s).toObject();
    if (options.contains(u"num_ctx"_s)) {
        // As contextSize() in provider.cpp, with the tools and their answers counted.
        constexpr qsizetype kAnswer = 2048;
        constexpr int kMost = 65536;
        const auto tokens = static_cast<quint64>(
            (QJsonDocument(root).toJson(QJsonDocument::Compact).size() / 3) + kAnswer);
        const int wanted =
            static_cast<int>(std::min<quint64>(std::bit_ceil(tokens), static_cast<quint64>(kMost)));
        options.insert(u"num_ctx"_s, std::max(wanted, options.value(u"num_ctx"_s).toInt()));
        root.insert(u"options"_s, options);
    } else if (!more) {
        root.insert(u"tool_choice"_s, u"none"_s);
    }
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

bool refusesTools(const QString& error) {
    return error.contains(u"tool", Qt::CaseInsensitive) ||
           error.contains(u"function call", Qt::CaseInsensitive);
}

} // namespace daylayer::core
