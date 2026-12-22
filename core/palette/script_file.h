// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <cstdint>
#include <utility>

// Script commands (CMD-100, CMD-101): the comments at the top of a script, and new scripts.
namespace daylayer::core {

// "# @daylayer.title Deploy" or "# @raycast.title Deploy" in the head of a script.
[[nodiscard]] QString scriptField(const QString& head, const QString& field);

struct ScriptArgument {
    QString prompt;                             // Empty when the script gives none.
    QList<std::pair<QString, QString>> choices; // Title and value, for a "dropdown".
    bool secret = false;                        // "password": not shown while it is typed.
    bool optional = false;
    bool encoded = false; // Percent-encoded before the script gets it.
};
// {"type": "dropdown", "placeholder": "Where", "data": [{"title": "Test", "value": "test"}]}
[[nodiscard]] ScriptArgument scriptArgument(const QString& json);

// What becomes of what a script prints: nothing, its last line as a message, its first line beside
// its name (CMD-147), or all of it. An unknown word is all of it.
enum class ScriptMode : std::uint8_t { Silent, Compact, Inline, Full };
[[nodiscard]] ScriptMode scriptMode(const QString& word);
// "10s", "1m", "12h" or "1d" in seconds, 10 at least; 0 for anything else.
[[nodiscard]] int refreshSeconds(const QString& time);

// The full path of `path` as a script in `folder` means it: "~/" is `home`, and a relative one
// starts at the script's own folder. Empty for an empty one or an address.
[[nodiscard]] QString scriptPath(const QString& path, const QString& folder, const QString& home);

enum class ScriptLanguage : std::uint8_t { Shell, Python };
// A script to start from, with every header line.
[[nodiscard]] QByteArray scriptTemplate(const QString& title, ScriptLanguage language);
// "Say hello!" becomes "say-hello.sh".
[[nodiscard]] QString scriptFileName(const QString& title, ScriptLanguage language);

} // namespace daylayer::core
