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
};
// {"type": "dropdown", "placeholder": "Where", "data": [{"title": "Test", "value": "test"}]}
[[nodiscard]] ScriptArgument scriptArgument(const QString& json);

// The full path of `path` as a script in `folder` means it: "~/" is `home`, and a relative one
// starts at the script's own folder. Empty for an empty one or an address.
[[nodiscard]] QString scriptPath(const QString& path, const QString& folder, const QString& home);

enum class ScriptLanguage : std::uint8_t { Shell, Python };
// A script to start from, with every header line.
[[nodiscard]] QByteArray scriptTemplate(const QString& title, ScriptLanguage language);
// "Say hello!" becomes "say-hello.sh".
[[nodiscard]] QString scriptFileName(const QString& title, ScriptLanguage language);

} // namespace daylayer::core
