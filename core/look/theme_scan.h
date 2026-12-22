// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

// Installed themes (SYS-116), read from the folders where desktops look for them.
namespace daylayer::core {

enum class ThemeKind : quint8 { Gtk, Shell, Icons, Cursors, Sounds };

// The folders for a kind, the user's own first.
[[nodiscard]] QStringList themeFolders(ThemeKind kind, const QString& home);
// The names of the themes in `folders`, sorted.
[[nodiscard]] QStringList themesIn(ThemeKind kind, const QStringList& folders);
// The style sheet of a GNOME Shell theme; empty when there is none.
[[nodiscard]] QString shellThemeFile(const QString& name, const QStringList& folders);
// The picture of an icon such as "folder", of a size near 48; empty when the theme has none.
[[nodiscard]] QString themeIcon(const QString& theme, const QString& icon,
                                const QStringList& folders);

} // namespace daylayer::core
