// SPDX-License-Identifier: GPL-3.0-or-later
// Colours: their codes in every common format, both ways, and colour maths (lighten, mix,
// contrast and so on). The formulas are those of CSS Color 4 and of Björn Ottosson's OKLab.
#include "core/answers/answers.h"

#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

// sRGB, each part 0 to 1.
struct Color {
    double r = 0;
    double g = 0;
    double b = 0;
    double alpha = 1;
};

using Triple = std::array<double, 3>;

constexpr double kFull = 255;
constexpr double kDegrees = 360;
constexpr double kHundred = 100;

double clamped(double value) {
    return std::clamp(value, 0.0, 1.0);
}

double toLinear(double c) {
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double fromLinear(double c) {
    return c <= 0.0031308 ? c * 12.92 : (1.055 * std::pow(c, 1 / 2.4)) - 0.055;
}

Triple times(const std::array<Triple, 3>& matrix, const Triple& v) {
    Triple result{};
    for (std::size_t row = 0; row < 3; ++row) {
        result.at(row) = (matrix.at(row).at(0) * v.at(0)) + (matrix.at(row).at(1) * v.at(1)) +
                         (matrix.at(row).at(2) * v.at(2));
    }
    return result;
}

Triple linearOf(const Color& c) {
    return {toLinear(c.r), toLinear(c.g), toLinear(c.b)};
}

Color fromLinearTriple(const Triple& v, double alpha) {
    return {.r = clamped(fromLinear(v.at(0))),
            .g = clamped(fromLinear(v.at(1))),
            .b = clamped(fromLinear(v.at(2))),
            .alpha = alpha};
}

// NOLINTBEGIN(readability-magic-numbers): the published matrices and constants.
// Linear sRGB to and from CIE XYZ with the D50 white of CSS lab(), Bradford-adapted.
constexpr std::array<Triple, 3> kToXyz{{{0.4360747, 0.3850649, 0.1430804},
                                        {0.2225045, 0.7168786, 0.0606169},
                                        {0.0139322, 0.0971045, 0.7141733}}};
constexpr std::array<Triple, 3> kFromXyz{{{3.1338561, -1.6168667, -0.4906146},
                                          {-0.9787684, 1.9161415, 0.0334540},
                                          {0.0719453, -0.2289914, 1.4052427}}};
constexpr Triple kWhite{0.96422, 1.0, 0.82521};
constexpr double kEpsilon = 216.0 / 24389.0;
constexpr double kKappa = 24389.0 / 27.0;

Triple labOf(const Color& c) {
    const Triple xyz = times(kToXyz, linearOf(c));
    Triple f{};
    for (std::size_t i = 0; i < 3; ++i) {
        const double t = xyz.at(i) / kWhite.at(i);
        f.at(i) = t > kEpsilon ? std::cbrt(t) : ((kKappa * t) + 16) / 116;
    }
    return {(116 * f.at(1)) - 16, 500 * (f.at(0) - f.at(1)), 200 * (f.at(1) - f.at(2))};
}

Color fromLab(const Triple& lab, double alpha) {
    const double fy = (lab.at(0) + 16) / 116;
    const double fx = (lab.at(1) / 500) + fy;
    const double fz = fy - (lab.at(2) / 200);
    const auto back = [](double f) {
        return f * f * f > kEpsilon ? f * f * f : ((116 * f) - 16) / kKappa;
    };
    const double y = lab.at(0) > kKappa * kEpsilon ? fy * fy * fy : lab.at(0) / kKappa;
    const Triple xyz{back(fx) * kWhite.at(0), y * kWhite.at(1), back(fz) * kWhite.at(2)};
    return fromLinearTriple(times(kFromXyz, xyz), alpha);
}

Triple oklabOf(const Color& c) {
    constexpr std::array<Triple, 3> kLms{{{0.4122214708, 0.5363325363, 0.0514459929},
                                          {0.2119034982, 0.6806995451, 0.1073969566},
                                          {0.0883024619, 0.2817188376, 0.6299787005}}};
    constexpr std::array<Triple, 3> kLab{{{0.2104542553, 0.7936177850, -0.0040720468},
                                          {1.9779984951, -2.4285922050, 0.4505937099},
                                          {0.0259040371, 0.7827717662, -0.8086757660}}};
    Triple lms = times(kLms, linearOf(c));
    for (double& part : lms) {
        part = std::cbrt(part);
    }
    return times(kLab, lms);
}

Color fromOklab(const Triple& lab, double alpha) {
    constexpr std::array<Triple, 3> kLms{{{1, 0.3963377774, 0.2158037573},
                                          {1, -0.1055613458, -0.0638541728},
                                          {1, -0.0894841775, -1.2914855480}}};
    constexpr std::array<Triple, 3> kRgb{{{4.0767416621, -3.3077115913, 0.2309699292},
                                          {-1.2684380046, 2.6097574011, -0.3413193965},
                                          {-0.0041960863, -0.7034186147, 1.7076147010}}};
    Triple lms = times(kLms, lab);
    for (double& part : lms) {
        part = part * part * part;
    }
    return fromLinearTriple(times(kRgb, lms), alpha);
}
// NOLINTEND(readability-magic-numbers)

// Lightness, chroma and hue from a, b; and back.
Triple polar(const Triple& lab) {
    double hue = std::atan2(lab.at(2), lab.at(1)) * kDegrees / (2 * std::numbers::pi);
    if (hue < 0) {
        hue += kDegrees;
    }
    return {lab.at(0), std::hypot(lab.at(1), lab.at(2)), hue};
}

Triple cartesian(const Triple& lch) {
    const double angle = lch.at(2) * 2 * std::numbers::pi / kDegrees;
    return {lch.at(0), lch.at(1) * std::cos(angle), lch.at(1) * std::sin(angle)};
}

// Hue in degrees, and the high and low part.
struct HueParts {
    double hue = 0;
    double high = 0;
    double low = 0;
};

HueParts hueOf(const Color& c) {
    const double high = std::max({c.r, c.g, c.b});
    const double low = std::min({c.r, c.g, c.b});
    const double range = high - low;
    double hue = 0;
    if (range > 0) {
        if (high == c.r) {
            hue = std::fmod(((c.g - c.b) / range) + 6, 6);
        } else {
            hue = high == c.g ? ((c.b - c.r) / range) + 2 : ((c.r - c.g) / range) + 4;
        }
    }
    return {.hue = hue * 60, .high = high, .low = low};
}

// Hue in degrees, saturation and lightness 0 to 1.
Triple hslOf(const Color& c) {
    const auto [hue, high, low] = hueOf(c);
    const double lightness = (high + low) / 2;
    const double range = high - low;
    const double saturation = range > 0 ? range / (1 - std::abs((2 * lightness) - 1)) : 0;
    return {hue, saturation, lightness};
}

Color fromHsl(double hue, double saturation, double lightness, double alpha) {
    const auto part = [&](double n) {
        const double k = std::fmod(n + (hue / 30), 12);
        const double a = saturation * std::min(lightness, 1 - lightness);
        return lightness - (a * std::max(-1.0, std::min({k - 3, 9 - k, 1.0})));
    };
    return {.r = clamped(part(0)), .g = clamped(part(8)), .b = clamped(part(4)), .alpha = alpha};
}

Color fromHsv(double hue, double saturation, double value, double alpha) {
    const double lightness = value * (1 - (saturation / 2));
    const double s = lightness == 0 || lightness == 1
                         ? 0
                         : (value - lightness) / std::min(lightness, 1 - lightness);
    return fromHsl(hue, s, lightness, alpha);
}

// A number with at most `places` decimals, without trailing zeros.
QString number(double value, int places) {
    QString text = QString::number(value, 'f', places);
    if (text.contains(u'.')) {
        while (text.endsWith(u'0')) {
            text.chop(1);
        }
        if (text.endsWith(u'.')) {
            text.chop(1);
        }
    }
    return text == u"-0" ? u"0"_s : text;
}

QString percent(double fraction) {
    return QString::number(std::lround(fraction * kHundred)) + u'%';
}

int byte(double part) {
    return static_cast<int>(std::lround(clamped(part) * kFull));
}

QString hexOf(const Color& c) {
    QString text = u"#%1%2%3"_s.arg(byte(c.r), 2, 16, QChar(u'0'))
                       .arg(byte(c.g), 2, 16, QChar(u'0'))
                       .arg(byte(c.b), 2, 16, QChar(u'0'));
    if (c.alpha < 1) {
        text += u"%1"_s.arg(byte(c.alpha), 2, 16, QChar(u'0'));
    }
    return text.toUpper();
}

// Every format, the hex code first.
QList<Answer> formats(const Color& c, const QString& detail = {}) {
    const auto [hue, saturation, lightness] = hslOf(c);
    const auto [hsvHue, high, low] = hueOf(c);
    const double value = high;
    const double hsvSaturation = high > 0 ? (high - low) / high : 0;
    const double black = 1 - high;
    const QString cmyk = black >= 1 ? u"cmyk(0%, 0%, 0%, 100%)"_s
                                    : u"cmyk(%1, %2, %3, %4)"_s.arg(
                                          percent((1 - c.r - black) / (1 - black)),
                                          percent((1 - c.g - black) / (1 - black)),
                                          percent((1 - c.b - black) / (1 - black)), percent(black));
    const Triple lab = labOf(c);
    const Triple lch = polar(lab);
    const Triple oklch = polar(oklabOf(c));
    const bool clear = c.alpha < 1;
    const QString alpha = clear ? u" / "_s + number(c.alpha, 2) : QString();
    const QList<std::pair<QString, QString>> all{
        {hexOf(c), u"Hex"_s},
        {clear ? u"rgba(%1, %2, %3, %4)"_s.arg(byte(c.r)).arg(byte(c.g)).arg(byte(c.b)).arg(
                     number(c.alpha, 2))
               : u"rgb(%1, %2, %3)"_s.arg(byte(c.r)).arg(byte(c.g)).arg(byte(c.b)),
         u"RGB"_s},
        {u"hsl(%1, %2, %3)"_s.arg(std::lround(hue)).arg(percent(saturation), percent(lightness)),
         u"HSL"_s},
        {u"hsv(%1, %2, %3)"_s.arg(std::lround(hsvHue)).arg(percent(hsvSaturation), percent(value)),
         u"HSV"_s},
        {u"hwb(%1 %2 %3%4)"_s.arg(std::lround(hue)).arg(percent(low), percent(black), alpha),
         u"HWB"_s},
        {cmyk, u"CMYK"_s},
        {u"lab(%1 %2 %3%4)"_s.arg(number(lab.at(0), 2), number(lab.at(1), 2), number(lab.at(2), 2),
                                  alpha),
         u"LAB"_s},
        {u"lch(%1 %2 %3%4)"_s.arg(number(lch.at(0), 2), number(lch.at(1), 2), number(lch.at(2), 1),
                                  alpha),
         u"LCH"_s},
        {u"oklch(%1 %2 %3%4)"_s.arg(number(oklch.at(0), 3), number(oklch.at(1), 3),
                                    number(oklch.at(2), 1), alpha),
         u"OKLCH"_s},
    };
    QList<Answer> result;
    for (const auto& [text, name] : all) {
        result.append({.text = text,
                       .detail = detail.isEmpty() ? name : detail + u", "_s + name,
                       .copy = text});
    }
    return result;
}

// A number of a colour function: "50%", "0.5", "120deg".
struct Part {
    double value = 0;
    bool percent = false;
};

std::optional<QList<Part>> partsOf(const QString& text) {
    QList<Part> result;
    const QStringList words = text.split(QRegularExpression(u"[\\s,/]+"_s), Qt::SkipEmptyParts);
    for (QString word : words) {
        Part part;
        if (word.endsWith(u'%')) {
            part.percent = true;
            word.chop(1);
        } else if (word.endsWith(u"deg")) {
            word.chop(3);
        }
        bool ok = false;
        part.value = word.toDouble(&ok);
        if (!ok || !std::isfinite(part.value)) {
            return std::nullopt;
        }
        result.append(part);
    }
    return result;
}

// A share 0 to 1: "50%" and "50" are both a half where `hundred` says plain numbers count to 100.
double share(const Part& part, bool hundred) {
    return part.percent || hundred ? part.value / kHundred : part.value;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one case per colour space.
std::optional<Color> fromFunction(const QString& name, const QList<Part>& parts) {
    const qsizetype count = parts.size();
    const bool cmyk = name == u"cmyk";
    if (count < 3 || count > (cmyk ? 5 : 4)) {
        return std::nullopt;
    }
    const double alpha = count == (cmyk ? 5 : 4) ? clamped(share(parts.back(), false)) : 1;
    const Part& first = parts.at(0);
    const Part& second = parts.at(1);
    const Part& third = parts.at(2);
    if (name.startsWith(u"rgb")) {
        const auto channel = [](const Part& p) {
            return clamped(p.percent ? p.value / kHundred : p.value / kFull);
        };
        return Color{
            .r = channel(first), .g = channel(second), .b = channel(third), .alpha = alpha};
    }
    if (name.startsWith(u"hsl")) {
        return fromHsl(std::fmod(first.value, kDegrees), clamped(share(second, true)),
                       clamped(share(third, true)), alpha);
    }
    if (name == u"hsv" || name == u"hsb") {
        return fromHsv(std::fmod(first.value, kDegrees), clamped(share(second, true)),
                       clamped(share(third, true)), alpha);
    }
    if (name == u"hwb") {
        const double white = clamped(share(second, true));
        const double black = clamped(share(third, true));
        if (white + black >= 1) {
            const double grey = white / (white + black);
            return Color{.r = grey, .g = grey, .b = grey, .alpha = alpha};
        }
        return fromHsv(std::fmod(first.value, kDegrees), 1 - (white / (1 - black)), 1 - black,
                       alpha);
    }
    if (cmyk) {
        if (count < 4) {
            return std::nullopt;
        }
        const double black = clamped(share(parts.at(3), true));
        const auto channel = [black](const Part& p) {
            return (1 - clamped(share(p, true))) * (1 - black);
        };
        return Color{
            .r = channel(first), .g = channel(second), .b = channel(third), .alpha = alpha};
    }
    if (name == u"lab" || name == u"lch") {
        const Triple values{first.value, second.value, third.value};
        return fromLab(name == u"lab" ? values : cartesian(values), alpha);
    }
    if (name == u"oklab" || name == u"oklch") {
        const double lightness = first.percent ? first.value / kHundred : first.value;
        const Triple values{lightness, second.value, third.value};
        return fromOklab(name == u"oklab" ? values : cartesian(values), alpha);
    }
    return std::nullopt;
}

const QString kColor =
    u"(#[0-9a-f]{3,4}|#[0-9a-f]{6}|#[0-9a-f]{8}|(?:rgba?|hsla?|hsv|hsb|hwb|cmyk|lab|lch|oklab|oklch)\\s*\\([^)]*\\))"_s;

std::optional<Color> parseColor(const QString& text) {
    static const QRegularExpression hex(u"^#([0-9a-f]{3,4}|[0-9a-f]{6}|[0-9a-f]{8})$"_s,
                                        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression function(
        u"^(rgba?|hsla?|hsv|hsb|hwb|cmyk|lab|lch|oklab|oklch)\\s*\\(([^)]*)\\)$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const QString trimmed = text.trimmed();
    if (const auto match = hex.match(trimmed); match.hasMatch()) {
        QString digits = match.captured(1);
        if (digits.size() <= 4) {
            QString longer;
            for (const QChar digit : std::as_const(digits)) {
                longer += QString(2, digit);
            }
            digits = longer;
        }
        const auto at = [&digits](qsizetype i) {
            return digits.sliced(i, 2).toInt(nullptr, 16) / kFull;
        };
        return Color{.r = at(0), .g = at(2), .b = at(4), .alpha = digits.size() == 8 ? at(6) : 1};
    }
    const auto match = function.match(trimmed);
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    const auto parts = partsOf(match.captured(2));
    return parts ? fromFunction(match.captured(1).toLower(), *parts) : std::nullopt;
}

double luminance(const Color& c) {
    const Triple linear = linearOf(c);
    return (0.2126 * linear.at(0)) + (0.7152 * linear.at(1)) + (0.0722 * linear.at(2));
}

// WCAG 2 contrast ratio and what it passes.
QList<Answer> contrast(const Color& front, const Color& back) {
    const double one = luminance(front);
    const double other = luminance(back);
    const double ratio = (std::max(one, other) + 0.05) / (std::min(one, other) + 0.05);
    const double shown = std::floor(ratio * kHundred) / kHundred; // 4.499 must not pass as 4.5.
    constexpr double kLarge = 3;
    constexpr double kNormal = 4.5;
    constexpr double kBest = 7;
    QString rating;
    if (shown >= kBest) {
        rating = u"AAA for all text"_s;
    } else if (shown >= kNormal) {
        rating = u"AA for all text, AAA for large text"_s;
    } else if (shown >= kLarge) {
        rating = u"AA for large text only"_s;
    } else {
        rating = u"Fails WCAG for text"_s;
    }
    const QString text = number(shown, 2) + u":1"_s;
    return {{.text = text,
             .detail = u"Contrast of %1 on %2: %3"_s.arg(hexOf(front), hexOf(back), rating),
             .copy = number(shown, 2)}};
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one case per phrase.
QList<Answer> colorMaths(const QString& query) {
    static const auto options = QRegularExpression::CaseInsensitiveOption;
    static const QRegularExpression change(u"^(lighten|darken|saturate|desaturate)\\s+"_s + kColor +
                                               u"\\s+(?:by\\s+)?(\\d+(?:\\.\\d+)?)\\s*%?$"_s,
                                           options);
    static const QRegularExpression single(
        u"^(invert|negate|complement|complementary|opposite|grayscale|greyscale)(?:\\s+of)?\\s+"_s +
            kColor + u"$"_s,
        options);
    static const QRegularExpression mix(
        u"^mix\\s+"_s + kColor + u"\\s*(?:and|with|\\+|,)?\\s*"_s + kColor +
            u"(?:\\s+(?:by\\s+|at\\s+)?(\\d+(?:\\.\\d+)?)\\s*%)?$"_s,
        options);
    static const QRegularExpression opacity(
        u"^"_s + kColor +
            u"\\s+(?:at\\s+|with\\s+)?(\\d+(?:\\.\\d+)?)\\s*%(?:\\s+(?:opacity|alpha))?$"_s,
        options);
    static const QRegularExpression ratio(u"^(?:contrast\\s+(?:of\\s+)?)?"_s + kColor +
                                              u"\\s*(?:on|and|vs|with|against|,)?\\s*"_s + kColor +
                                              u"$"_s,
                                          options);
    if (const auto match = change.match(query); match.hasMatch()) {
        const auto color = parseColor(match.captured(2));
        if (!color) {
            return {};
        }
        auto [hue, saturation, lightness] = hslOf(*color);
        const double amount = match.captured(3).toDouble() / kHundred;
        const QString what = match.captured(1).toLower();
        if (what == u"lighten" || what == u"darken") {
            lightness = clamped(lightness + (what == u"lighten" ? amount : -amount));
        } else {
            saturation = clamped(saturation + (what == u"saturate" ? amount : -amount));
        }
        const QString done = what.endsWith(u'e') ? what + u'd' : what + u"ed"_s; // "Darkened".
        return formats(fromHsl(hue, saturation, lightness, color->alpha),
                       done.first(1).toUpper() + done.sliced(1));
    }
    if (const auto match = single.match(query); match.hasMatch()) {
        const auto color = parseColor(match.captured(2));
        if (!color) {
            return {};
        }
        const QString what = match.captured(1).toLower();
        if (what == u"invert" || what == u"negate") {
            return formats(
                {.r = 1 - color->r, .g = 1 - color->g, .b = 1 - color->b, .alpha = color->alpha},
                u"Inverted"_s);
        }
        if (what.startsWith(u"gr")) {
            const double grey = fromLinear(luminance(*color));
            return formats({.r = grey, .g = grey, .b = grey, .alpha = color->alpha}, u"Grey"_s);
        }
        const auto [hue, saturation, lightness] = hslOf(*color);
        return formats(fromHsl(std::fmod(hue + 180, kDegrees), saturation, lightness, color->alpha),
                       u"Complementary"_s);
    }
    if (const auto match = mix.match(query); match.hasMatch()) {
        const auto one = parseColor(match.captured(1));
        const auto other = parseColor(match.captured(2));
        const double weight =
            match.captured(3).isEmpty() ? 0.5 : clamped(match.captured(3).toDouble() / kHundred);
        if (!one || !other) {
            return {};
        }
        const auto blend = [weight](double a, double b) {
            return (a * (1 - weight)) + (b * weight);
        };
        return formats({.r = blend(one->r, other->r),
                        .g = blend(one->g, other->g),
                        .b = blend(one->b, other->b),
                        .alpha = blend(one->alpha, other->alpha)},
                       u"Mixed"_s);
    }
    if (const auto match = opacity.match(query); match.hasMatch()) {
        auto color = parseColor(match.captured(1));
        if (!color) {
            return {};
        }
        color->alpha = clamped(match.captured(2).toDouble() / kHundred);
        return formats(*color, u"At %1% opacity"_s.arg(match.captured(2)));
    }
    if (const auto match = ratio.match(query); match.hasMatch()) {
        const auto front = parseColor(match.captured(1));
        const auto back = parseColor(match.captured(2));
        return front && back ? contrast(*front, *back) : QList<Answer>();
    }
    return {};
}

} // namespace

QList<Answer> colorAnswers(const QString& query) {
    if (const auto color = parseColor(query)) {
        return formats(*color);
    }
    return colorMaths(query.simplified());
}

} // namespace daylayer::core
