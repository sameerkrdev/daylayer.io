// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

// Colour themes (CMD-084 to CMD-086): one set of the colours in ui/tokens/Tokens.qml, for the
// light or for the dark look. Files are JSON:
// {"daylayerTheme": 1, "name": "Dusk", "appearance": "dark", "colors": {"canvas": "#101418"}}
namespace daylayer::core {

using ThemeColors = QMap<QString, QString>; // Name to "#RRGGBB".

struct Theme {
    QString name;
    bool dark = false;
    ThemeColors colors; // One that is missing stays as Daylayer's own.
};

struct ReadTheme {
    Theme theme;
    QString error; // What is wrong with the file; empty for none.
};

// The colours a theme may set, as Tokens.qml names them. `surfaceEnd` is the lower end of the
// palette's background, which starts as `surface` (CMD-148).
[[nodiscard]] const QStringList& themeColorNames();
// Strict, as the file may come from anyone: only the fields above, known colour names and
// "#RRGGBB" values.
[[nodiscard]] ReadTheme themeFromJson(const QByteArray& json);
[[nodiscard]] QByteArray themeToJson(const Theme& theme);

// WCAG 2 contrast between two "#RRGGBB" colours, 1 to 21, rounded down to hundredths.
[[nodiscard]] double contrastRatio(const QString& one, const QString& other);

struct LowContrast {
    QString front;
    QString back;
    double ratio = 0;
};
// Pairs of text and what is behind it that are under 4.5:1. `colors` has every colour.
[[nodiscard]] QList<LowContrast> lowContrast(const ThemeColors& colors);

} // namespace daylayer::core
