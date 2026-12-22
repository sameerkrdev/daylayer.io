// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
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

    bool operator==(const AiProvider&) const = default;
};

struct AiMessage {
    QString role; // "system", "user" or "assistant".
    QString text;

    bool operator==(const AiMessage&) const = default;
};

// Whether the address is this computer's own.
[[nodiscard]] bool isLoopback(const QUrl& url);
// An address a key and texts may be sent to: https, or http to this computer only.
[[nodiscard]] bool isAllowedAddress(const QString& address);
// Scheme, host and port: what a stored key belongs to.
[[nodiscard]] QString serverOf(const QString& address);
// The address of a provider's `path`, such as "chat/completions".
[[nodiscard]] QUrl aiUrl(const AiProvider& provider, const QString& path);
// Ollama passes some models on to its own servers; their names end with "cloud".
[[nodiscard]] bool isOllamaCloud(const QString& model);
// Whether a name can be given to a command line as a model.
[[nodiscard]] bool isModelName(const QString& model);
[[nodiscard]] bool isVariableName(const QString& name);

// What to send for an answer: JSON for the HTTP APIs, a text for Claude's standard input.
[[nodiscard]] QByteArray aiRequest(AiApi api, const QString& model,
                                   const QList<AiMessage>& messages);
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

private:
    [[nodiscard]] QString readLine(QByteArray line);

    AiApi m_api;
    QByteArray m_rest;
    QString m_error;
    bool m_done = false;
    bool m_tooLong = false;
};

} // namespace daylayer::core
