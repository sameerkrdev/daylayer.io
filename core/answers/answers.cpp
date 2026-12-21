// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/answers.h"

#include "core/answers/calculator.h"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>

namespace daylayer::core {

using namespace Qt::StringLiterals;

QList<Answer> colorAnswers(const QString& query) {
    static const QRegularExpression hex(u"^#([0-9a-f]{3}|[0-9a-f]{6})$"_s,
                                        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression rgb(
        u"^rgb\\s*\\(\\s*(\\d{1,3})\\s*,\\s*(\\d{1,3})\\s*,\\s*(\\d{1,3})\\s*\\)$"_s,
        QRegularExpression::CaseInsensitiveOption);
    QList<int> parts;
    if (const auto match = hex.match(query); match.hasMatch()) {
        QString digits = match.captured(1);
        if (digits.size() == 3) {
            digits = QString(2, digits.at(0)) + QString(2, digits.at(1)) + QString(2, digits.at(2));
        }
        for (const qsizetype at : {0, 2, 4}) {
            parts.append(digits.sliced(at, 2).toInt(nullptr, 16));
        }
    } else if (const auto values = rgb.match(query); values.hasMatch()) {
        for (const int group : {1, 2, 3}) {
            parts.append(std::min(255, values.captured(group).toInt()));
        }
    } else {
        return {};
    }
    const double r = parts.at(0) / 255.0;
    const double g = parts.at(1) / 255.0;
    const double b = parts.at(2) / 255.0;
    const double high = std::max({r, g, b});
    const double low = std::min({r, g, b});
    const double range = high - low;
    const double lightness = (high + low) / 2;
    double hue = 0;
    double saturation = 0;
    if (range > 0) {
        saturation = range / (1 - std::abs((2 * lightness) - 1));
        if (high == r) {
            hue = std::fmod(((g - b) / range) + 6, 6);
        } else {
            hue = high == g ? ((b - r) / range) + 2 : ((r - g) / range) + 4;
        }
    }
    const QString hexText = u"#%1%2%3"_s.arg(parts.at(0), 2, 16, QChar(u'0'))
                                .arg(parts.at(1), 2, 16, QChar(u'0'))
                                .arg(parts.at(2), 2, 16, QChar(u'0'))
                                .toUpper();
    const QString rgbText = u"rgb(%1, %2, %3)"_s.arg(parts.at(0)).arg(parts.at(1)).arg(parts.at(2));
    const QString hslText = u"hsl(%1, %2%, %3%)"_s.arg(std::lround(hue * 60))
                                .arg(std::lround(saturation * 100))
                                .arg(std::lround(lightness * 100));
    return {{.text = hexText, .detail = u"Hex"_s, .copy = hexText},
            {.text = rgbText, .detail = u"RGB"_s, .copy = rgbText},
            {.text = hslText, .detail = u"HSL"_s, .copy = hslText}};
}

QList<Answer> answersTo(const QString& query, const QDateTime& now) {
    // "what is 20% of 80", "2 + 2 =": the question around the sum is left out.
    static const QRegularExpression filler(
        u"^(?:what\\s+is|what's|whats|how\\s+much\\s+is|calculate|convert)\\s+|\\s*[=?]+$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const QString text = query.simplified().remove(filler);
    for (QList<Answer> found : {colorAnswers(text), unitAnswers(text), dateAnswers(text, now),
                                generatorAnswers(query.trimmed(), now)}) {
        if (!found.isEmpty()) {
            return found;
        }
    }
    if (!looksLikeCalculation(text)) {
        return {};
    }
    const auto value = calculate(text);
    if (!value) {
        return {};
    }
    return {{.text = formatGrouped(*value), .detail = text, .copy = formatNumber(*value)}};
}

} // namespace daylayer::core
