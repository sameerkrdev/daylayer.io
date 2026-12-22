// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QString>

#include <optional>

namespace daylayer::core {

// What is known about a model (AI-092). Servers say more or less of it: what is left empty is not
// known, which is not the same as "no".
struct AiModelInfo {
    qint64 size = 0;      // Bytes on this computer.
    int context = 0;      // Tokens that it can read at once.
    QString parameters{}; // "3.2B".
    std::optional<bool> sees{};
    std::optional<bool> thinks{};
    std::optional<bool> tools{};

    bool operator==(const AiModelInfo&) const = default;
};

// What a list of models says about each, by name: Ollama's /api/tags, or the /models of an
// OpenAI-compatible server, where OpenRouter, Groq, Mistral and vLLM add to the standard.
[[nodiscard]] QHash<QString, AiModelInfo> aiModelInfos(const QByteArray& reply);
// `info` with what Ollama's /api/show says about the model.
[[nodiscard]] AiModelInfo withOllamaDetails(AiModelInfo info, const QByteArray& reply);

[[nodiscard]] QJsonObject toJson(const AiModelInfo& info);
[[nodiscard]] AiModelInfo modelInfoFrom(const QJsonObject& json);

} // namespace daylayer::core
