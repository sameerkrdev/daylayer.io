// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <utility>

// What a tool is, and who allows it (ADR 0026). Everything here is decided without the model.
namespace daylayer::core {

enum class ToolKind : std::uint8_t {
    Reads,   // Daylayer's own, and only looks.
    Changes, // Changes something on this computer that can be changed back.
    Sends,   // Something leaves this computer.
    Runs,    // An outside program does as it likes.
};

struct AiTool {
    QString name;  // As the model calls it: letters, digits, "_" and "-".
    QString group; // What "@" names: "files", or an MCP server's own short name.
    QString title;
    QString description;    // For the model.
    QJsonObject parameters; // A JSON schema.
    ToolKind kind = ToolKind::Runs;
    bool outside = true;  // Its answers may hold text that others wrote.
    QString server{};     // The MCP server's id; empty for Daylayer's own.
    QString serverTool{}; // What that server calls it.
};

// What the user said about a tool.
struct ToolRule {
    bool on = false;
    bool always = false;
    bool shared = false; // `daylayer mcp` offers it.
    QString seen{};      // fingerprint() when it was turned on; for tools of MCP servers.

    bool operator==(const ToolRule&) const = default;
};

enum class Verdict : std::uint8_t { Run, Ask, Refuse };

[[nodiscard]] QString fingerprint(const AiTool& tool);
// Whether it is on, and still the tool that the user turned on.
[[nodiscard]] bool isOn(const AiTool& tool, const ToolRule& rule);
// Whether the user may say "always" to it.
[[nodiscard]] bool canAlways(const AiTool& tool);
// Whether `daylayer mcp` may offer it (ADR 0027).
[[nodiscard]] bool canShare(const AiTool& tool);
// `everything` is the switch for all tools; `outside` is whether the chat holds text that did not
// come from the user.
[[nodiscard]] Verdict verdictOn(const AiTool& tool, const ToolRule& rule, bool everything,
                                bool outside);

// How much one answer may do (AI-115).
class ToolBudget {
public:
    static constexpr int kRounds = 8;
    static constexpr int kCalls = 20;
    [[nodiscard]] bool takeRound() { return ++m_rounds <= kRounds; }
    [[nodiscard]] bool takeCall() { return ++m_calls <= kCalls; }

private:
    int m_rounds = 0;
    int m_calls = 0;
};

// The tools as the APIs want them.
[[nodiscard]] QJsonArray toolList(const QList<AiTool>& tools);
// `text` with everything that cannot be seen, or that turns the reading direction, written out as
// ‹U+202E›. Line breaks and tabs stay.
[[nodiscard]] QString visibleText(const QString& text);
// Each argument with its whole value, for the card.
[[nodiscard]] QList<std::pair<QString, QString>> shownArguments(const QJsonObject& arguments);
// A tool's answer for the model: cut when it is long, and marked as data.
[[nodiscard]] QString toolResult(const AiTool& tool, const QString& text);

// The names after "@" in `text` that are in `known`, each once (AI-117).
[[nodiscard]] QStringList mentionsIn(const QString& text, const QStringList& known);
// A name to use after "@" and in a tool's name: "My server!" gives "my-server".
[[nodiscard]] QString shortName(const QString& name);

} // namespace daylayer::core
