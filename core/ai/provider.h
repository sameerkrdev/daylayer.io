// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/model_info.h"
#include "core/ai/tools/tool_call.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <cstdint>

// What is said to and read from the AIs that Daylayer can ask (AI-040 to AI-043). Pure text and
// JSON; app/ai does the talking.
namespace daylayer::core {

enum class AiApi : std::uint8_t {
    Ollama, // Ollama's own HTTP API, on this computer.
    OpenAi, // "OpenAI-compatible": /chat/completions, as most services and local servers have.
    Claude, // Claude Code's command line.
};

struct AiProvider {
    QString id;
    QString name;
    AiApi api = AiApi::OpenAi;
    QString address;     // Up to and with "/v1", or Ollama's address. Empty for Claude.
    QString keyVariable; // The environment variable that has the key; empty for the keyring.
    QStringList models;  // As the server last listed them.
    QHash<QString, AiModelInfo> infos{}; // What it said about them, by name.

    bool operator==(const AiProvider&) const = default;
};

struct AiMessage {
    QString role; // "system", "user", "assistant" or "tool".
    QString text;
    QList<QByteArray> pictures{}; // PNG or JPEG files.
    QList<AiToolCall> calls{};    // What an assistant's message asked tools for.
    // Of a "tool" message: which call it answers.
    QString callId{};
    QString tool{};

    bool operator==(const AiMessage&) const = default;
};

// How a model should answer (AI-090, AI-091). Empty leaves it to the model.
struct AiOptions {
    QString effort{};     // How long it thinks first: "none", "low", "medium" or "high".
    QString creativity{}; // "none", "low", "medium" or "high".
    AiModelInfo model{};
};

// Whether the address is this computer's own.
[[nodiscard]] bool isLoopback(const QUrl& url);
// An address a key and texts may be sent to: https, or http to this computer only.
[[nodiscard]] bool isAllowedAddress(const QString& address);
// Scheme, host and port: what a stored key belongs to.
[[nodiscard]] QString serverOf(const QString& address);
// The first Claude Code with all options that Daylayer runs it with; --safe-mode is the newest.
inline constexpr QLatin1StringView kOldestClaude("2.1.169");
// Whether what `claude --version` says is older; a text without a version is not.
[[nodiscard]] bool isOldClaude(const QString& said);
// Where npm puts programs, by the user's .npmrc; empty when it does not say.
[[nodiscard]] QString npmPrefixIn(const QByteArray& npmrc, const QString& home);
// The address of a provider's `path`, such as "chat/completions".
[[nodiscard]] QUrl aiUrl(const AiProvider& provider, const QString& path);
// Ollama passes some models on to its own servers; their names end with "cloud".
[[nodiscard]] bool isOllamaCloud(const QString& model);
// Whether a name can be given to a command line as a model.
[[nodiscard]] bool isModelName(const QString& model);
[[nodiscard]] bool isVariableName(const QString& name);

// What to send for an answer: JSON for the HTTP APIs, a text for Claude's standard input.
// With pictures, Claude's is a line of JSON (--input-format stream-json).
[[nodiscard]] QByteArray aiRequest(AiApi api, const QString& model,
                                   const QList<AiMessage>& messages, const AiOptions& options = {});
[[nodiscard]] bool hasPictures(const QList<AiMessage>& messages);
// The efforts that can be chosen for a model, in the words of AiOptions; empty when there is no
// choice.
[[nodiscard]] QStringList aiEfforts(AiApi api, const QString& model, const AiModelInfo& info);
// Claude Code has no option for it.
[[nodiscard]] constexpr bool hasCreativity(AiApi api) {
    return api != AiApi::Claude;
}
// About how many tokens the messages are: three characters each, on the safe side for English.
[[nodiscard]] qsizetype aiTokens(const QList<AiMessage>& messages);
// How many tokens a conversation may have with this model, the answer included.
[[nodiscard]] int aiRoom(AiApi api, const AiModelInfo& info);
// What is wrong with a provider's settings, before anything is asked; one of the messages of
// app/ai: "address" or "variable". Empty when nothing is.
[[nodiscard]] QString providerProblem(const AiProvider& provider);
// The models in a server's list.
[[nodiscard]] QStringList aiModels(AiApi api, const QByteArray& reply);
// What a server's error says, or nothing.
[[nodiscard]] QString aiErrorText(const QByteArray& reply);

// Reads an answer as it arrives, in pieces that end anywhere.
class AiStream {
public:
    explicit AiStream(AiApi api) : m_api(api) {}

    // The text that these bytes add to the answer.
    [[nodiscard]] QString feed(const QByteArray& bytes);
    // After the last bytes: the rest, when they had no line end.
    [[nodiscard]] QString finish() { return feed("\n"); }
    // The model said that it was done. Otherwise the answer was cut off.
    [[nodiscard]] bool done() const { return m_done; }
    // The model stopped at its length limit.
    [[nodiscard]] bool tooLong() const { return m_tooLong; }
    [[nodiscard]] const QString& error() const { return m_error; }
    // The tools that the model wants to use before it goes on.
    [[nodiscard]] QList<AiToolCall> calls() const { return m_calls.calls(); }

private:
    [[nodiscard]] QString readLine(QByteArray line);

    AiApi m_api;
    QByteArray m_rest;
    QString m_error;
    ToolCallReader m_calls;
    bool m_done = false;
    bool m_tooLong = false;
};

} // namespace daylayer::core
