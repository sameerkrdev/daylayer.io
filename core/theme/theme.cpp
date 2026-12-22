// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/theme/theme.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxFile = qsizetype{64} * 1024;
constexpr qsizetype kMaxName = 40;
constexpr double kEnough = 4.5; // WCAG AA for normal text.

const QString kFormat = u"daylayerTheme"_s;

bool isColor(const QString& text) {
    static const QRegularExpression hex(u"\\A#[0-9A-Fa-f]{6}\\z"_s);
    return hex.match(text).hasMatch();
}

ReadTheme wrong(const QString& error) {
    return {.theme = {}, .error = error};
}

double luminance(const QString& color) {
    constexpr std::array<double, 3> kWeights{0.2126, 0.7152, 0.0722};
    double sum = 0;
    for (std::size_t i = 0; i < kWeights.size(); ++i) {
        const int value = color.mid(1 + (2 * static_cast<qsizetype>(i)), 2).toInt(nullptr, 16);
        const double part = value / 255.0;
        sum += kWeights.at(i) *
               (part <= 0.04045 ? part / 12.92 : std::pow((part + 0.055) / 1.055, 2.4));
    }
    return sum;
}

} // namespace

const QStringList& themeColorNames() {
    static const QStringList names{u"canvas"_s,     u"side"_s,     u"surface"_s,   u"elevated"_s,
                                   u"selected"_s,   u"fill"_s,     u"chip"_s,      u"text"_s,
                                   u"muted"_s,      u"border"_s,   u"error"_s,     u"accent"_s,
                                   u"accentFill"_s, u"onAccent"_s, u"surfaceEnd"_s};
    return names;
}

ReadTheme themeFromJson(const QByteArray& json) {
    if (json.size() > kMaxFile) {
        return wrong(u"The file is too large for a theme."_s);
    }
    const QJsonDocument document = QJsonDocument::fromJson(json);
    const QJsonObject root = document.object();
    if (root.value(kFormat).toInt() != 1) {
        return wrong(u"This is not a Daylayer theme."_s);
    }
    static const QStringList fields{kFormat, u"name"_s, u"appearance"_s, u"colors"_s};
    for (auto it = root.begin(); it != root.end(); ++it) {
        if (!fields.contains(it.key())) {
            return wrong(u"Unknown field “%1”."_s.arg(it.key().left(kMaxName)));
        }
    }
    Theme theme;
    theme.name = root.value(u"name"_s).toString().trimmed();
    if (theme.name.isEmpty() || theme.name.size() > kMaxName ||
        !std::ranges::all_of(theme.name, [](QChar c) { return c.isPrint(); })) {
        return wrong(u"The theme needs a name of up to 40 characters."_s);
    }
    const QString appearance = root.value(u"appearance"_s).toString();
    if (appearance != u"light" && appearance != u"dark") {
        return wrong(u"“appearance” has to be “light” or “dark”."_s);
    }
    theme.dark = appearance == u"dark";
    const QJsonObject colors = root.value(u"colors"_s).toObject();
    if (colors.isEmpty()) {
        return wrong(u"The theme has no colours."_s);
    }
    for (auto it = colors.begin(); it != colors.end(); ++it) {
        if (!themeColorNames().contains(it.key())) {
            return wrong(u"Unknown colour “%1”."_s.arg(it.key().left(kMaxName)));
        }
        const QString value = it.value().toString();
        if (!isColor(value)) {
            return wrong(u"The colour “%1” has to be written as #RRGGBB."_s.arg(it.key()));
        }
        theme.colors.insert(it.key(), value.toUpper());
    }
    return {.theme = theme, .error = {}};
}

QByteArray themeToJson(const Theme& theme) {
    QJsonObject colors;
    for (auto it = theme.colors.begin(); it != theme.colors.end(); ++it) {
        colors.insert(it.key(), it.value());
    }
    return QJsonDocument(QJsonObject{{kFormat, 1},
                                     {u"name"_s, theme.name},
                                     {u"appearance"_s, theme.dark ? u"dark"_s : u"light"_s},
                                     {u"colors"_s, colors}})
        .toJson();
}

double contrastRatio(const QString& one, const QString& other) {
    if (!isColor(one) || !isColor(other)) {
        return 1;
    }
    const auto [dim, bright] = std::minmax({luminance(one), luminance(other)});
    constexpr double kHundred = 100; // Rounded down: 4.499 must not pass as 4.5.
    return std::floor((bright + 0.05) / (dim + 0.05) * kHundred) / kHundred;
}

QList<LowContrast> lowContrast(const ThemeColors& colors) {
    static const QList<std::pair<QString, QStringList>> pairs{
        {u"text"_s,
         {u"canvas"_s, u"side"_s, u"surface"_s, u"elevated"_s, u"selected"_s, u"fill"_s, u"chip"_s,
          u"surfaceEnd"_s}},
        {u"muted"_s,
         {u"canvas"_s, u"side"_s, u"surface"_s, u"elevated"_s, u"selected"_s, u"surfaceEnd"_s}},
        {u"error"_s, {u"canvas"_s, u"surface"_s, u"surfaceEnd"_s}},
        {u"accent"_s, {u"canvas"_s, u"surface"_s, u"surfaceEnd"_s}},
        {u"onAccent"_s, {u"accentFill"_s}}};
    QList<LowContrast> result;
    for (const auto& [front, backs] : pairs) {
        for (const QString& back : backs) {
            if (back == u"surfaceEnd" && !colors.contains(back)) {
                continue; // The palette has one colour, `surface`.
            }
            const double ratio = contrastRatio(colors.value(front), colors.value(back));
            if (ratio < kEnough) {
                result.append({.front = front, .back = back, .ratio = ratio});
            }
        }
    }
    return result;
}

} // namespace daylayer::core
