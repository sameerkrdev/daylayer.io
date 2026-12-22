// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/model_info.h"

#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>
#include <limits>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

int tokens(const QJsonValue& value) {
    return static_cast<int>(
        std::clamp(value.toDouble(), 0.0, double{std::numeric_limits<int>::max()}));
}

std::optional<bool> maybe(const QJsonValue& value) {
    return value.isBool() ? std::optional(value.toBool()) : std::nullopt;
}

} // namespace

QHash<QString, AiModelInfo> aiModelInfos(const QByteArray& reply) {
    const QJsonObject root = QJsonDocument::fromJson(reply).object();
    const bool ollama = root.contains(u"models"_s) && !root.contains(u"data"_s);
    const QJsonArray list = root.value(ollama ? u"models"_s : u"data"_s).toArray();
    QHash<QString, AiModelInfo> result;
    for (const QJsonValue value : list) {
        const QJsonObject entry = value.toObject();
        AiModelInfo info;
        info.size = std::max(0LL, entry.value(u"size"_s).toInteger());
        info.parameters = entry.value(u"details"_s)[u"parameter_size"].toString();
        for (const QString& name : {u"context_length"_s, u"context_window"_s,
                                    u"max_context_length"_s, u"max_model_len"_s}) {
            info.context = std::max(info.context, tokens(entry.value(name)));
        }
        const QJsonValue inputs = entry.value(u"architecture"_s)[u"input_modalities"];
        if (inputs.isArray()) {
            info.sees = inputs.toArray().contains(u"image"_s);
        }
        const QJsonValue parameters = entry.value(u"supported_parameters"_s);
        if (parameters.isArray()) {
            info.thinks = parameters.toArray().contains(u"reasoning"_s);
            info.tools = parameters.toArray().contains(u"tools"_s);
        }
        const QJsonObject abilities = entry.value(u"capabilities"_s).toObject();
        if (const auto sees = maybe(abilities.value(u"vision"_s))) {
            info.sees = sees;
        }
        if (const auto tools = maybe(abilities.value(u"function_calling"_s))) {
            info.tools = tools;
        }
        if (info != AiModelInfo()) {
            result.insert(entry.value(ollama ? u"name"_s : u"id"_s).toString(), info);
        }
    }
    return result;
}

AiModelInfo withOllamaDetails(AiModelInfo info, const QByteArray& reply) {
    const QJsonObject root = QJsonDocument::fromJson(reply).object();
    const QJsonObject details = root.value(u"model_info"_s).toObject();
    for (auto it = details.begin(); it != details.end(); ++it) {
        if (it.key().endsWith(u".context_length"_s)) { // "llama.context_length" and the like.
            info.context = tokens(it.value());
        }
    }
    if (const QString size = root.value(u"details"_s)[u"parameter_size"].toString();
        !size.isEmpty()) {
        info.parameters = size;
    }
    const QJsonValue abilities = root.value(u"capabilities"_s); // Not from old versions.
    if (abilities.isArray()) {
        info.sees = abilities.toArray().contains(u"vision"_s);
        info.thinks = abilities.toArray().contains(u"thinking"_s);
        info.tools = abilities.toArray().contains(u"tools"_s);
    }
    return info;
}

QJsonObject toJson(const AiModelInfo& info) {
    QJsonObject json{
        {u"size"_s, info.size}, {u"context"_s, info.context}, {u"parameters"_s, info.parameters}};
    const auto add = [&json](const QString& name, const std::optional<bool>& value) {
        if (value) {
            json.insert(name, *value);
        }
    };
    add(u"sees"_s, info.sees);
    add(u"thinks"_s, info.thinks);
    add(u"tools"_s, info.tools);
    return json;
}

AiModelInfo modelInfoFrom(const QJsonObject& json) {
    return {.size = json.value(u"size"_s).toInteger(),
            .context = tokens(json.value(u"context"_s)),
            .parameters = json.value(u"parameters"_s).toString(),
            .sees = maybe(json.value(u"sees"_s)),
            .thinks = maybe(json.value(u"thinks"_s)),
            .tools = maybe(json.value(u"tools"_s))};
}

} // namespace daylayer::core
