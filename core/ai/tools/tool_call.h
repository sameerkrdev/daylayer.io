// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>

// How a model asks for a tool, in the APIs of Ollama and of OpenAI-compatible servers (AI-111).
namespace daylayer::core {

struct AiToolCall {
    QString id; // The server's; Ollama gives none.
    QString name;
    QJsonObject arguments;
    bool broken = false; // The arguments were not a JSON object.
    QJsonObject extra{}; // What Gemini wants back with the call ("extra_content").

    bool operator==(const AiToolCall&) const = default;
};

// Puts together the calls that arrive in pieces.
class ToolCallReader {
public:
    void addOpenAi(const QJsonArray& pieces);
    void addOllama(const QJsonArray& calls);
    [[nodiscard]] QList<AiToolCall> calls() const;

private:
    struct Part {
        int index = 0;
        QString id;
        QString name;
        QString arguments;
        QJsonObject extra;
    };
    QList<Part> m_parts;
};

// Adds the calls of an "assistant" message to its JSON.
void addCalls(QJsonObject& message, const QList<AiToolCall>& calls, bool ollama);
// The request with these tools in it ([{type, function}]), and for Ollama with room for them.
// Without `more`, the model is told to answer without them; they have to stay in the request, as
// some services refuse earlier calls otherwise.
[[nodiscard]] QByteArray withTools(const QByteArray& request, const QJsonArray& tools,
                                   bool more = true);
// Whether a server's error says that the model takes no tools (AI-112).
[[nodiscard]] bool refusesTools(const QString& error);

} // namespace daylayer::core
