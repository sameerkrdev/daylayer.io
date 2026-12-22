// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/answers.h"
#include "core/answers/calculator.h"

#include <QRegularExpression>
#include <QStringList>

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

enum class Kind : std::uint8_t {
    Length,
    Mass,
    Time,
    Data,
    Speed,
    Area,
    Volume,
    Temperature,
    Pressure,
    Energy,
    Power,
    Angle,
    Frequency,
};

// `value` of this unit is (value + offset) * factor of the kind's base unit. The first name is
// shown. Names that differ only in case ("Mb", "MB") are told apart.
struct Unit {
    Kind kind;
    const char16_t* names;
    double factor;
    double offset = 0;
};

// NOLINTBEGIN(modernize-use-designated-initializers): a table.
constexpr auto kUnits = std::to_array<Unit>({
    {Kind::Length, u"mm|millimeter|millimeters|millimetre|millimetres", 0.001},
    {Kind::Length, u"cm|centimeter|centimeters|centimetre|centimetres", 0.01},
    {Kind::Length, u"m|meter|meters|metre|metres", 1},
    {Kind::Length, u"km|kms|kilometer|kilometers|kilometre|kilometres", 1000},
    {Kind::Length, u"in|inch|inches", 0.0254},
    {Kind::Length, u"ft|foot|feet", 0.3048},
    {Kind::Length, u"yd|yard|yards", 0.9144},
    {Kind::Length, u"mi|mile|miles", 1609.344},
    {Kind::Length, u"nmi|nautical mile|nautical miles", 1852},
    // CSS: 96 pixels to the inch, 16 to the rem unless the user sets another (unitFactor()).
    {Kind::Length, u"px|pixel|pixels", 0.0254 / 96},
    {Kind::Length, u"rem|em", 0.0254 / 6},
    {Kind::Mass, u"mg|milligram|milligrams", 1e-6},
    {Kind::Mass, u"g|gram|grams", 0.001},
    {Kind::Mass, u"kg|kgs|kilo|kilos|kilogram|kilograms", 1},
    {Kind::Mass, u"t|tonne|tonnes", 1000},
    {Kind::Mass, u"oz|ounce|ounces", 0.028349523125},
    {Kind::Mass, u"lb|lbs|pound|pounds", 0.45359237},
    {Kind::Mass, u"st|stone", 6.35029318},
    {Kind::Time, u"ms|millisecond|milliseconds", 0.001},
    {Kind::Time, u"s|sec|secs|second|seconds", 1},
    {Kind::Time, u"min|mins|minute|minutes", 60},
    {Kind::Time, u"h|hr|hrs|hour|hours", 3600},
    {Kind::Time, u"days|d|day", 86400},
    {Kind::Time, u"weeks|week", 604800},
    // Eight-hour days and forty-hour weeks.
    {Kind::Time, u"workdays|workday|work days|work day", 28800},
    {Kind::Time, u"workweeks|workweek|work weeks|work week", 144000},
    {Kind::Time, u"months|month", 2629800},
    {Kind::Time, u"years|year|yr|yrs", 31557600},
    {Kind::Data, u"bit|bits|b", 0.125},
    {Kind::Data, u"B|byte|bytes", 1},
    {Kind::Data, u"kb|kbit|kilobit|kilobits", 125},
    {Kind::Data, u"Mb|mbit|megabit|megabits", 125e3},
    {Kind::Data, u"Gb|gbit|gigabit|gigabits", 125e6},
    {Kind::Data, u"KB|kB|kilobyte|kilobytes", 1e3},
    {Kind::Data, u"MB|megabyte|megabytes|mb", 1e6},
    {Kind::Data, u"GB|gigabyte|gigabytes|gb", 1e9},
    {Kind::Data, u"TB|terabyte|terabytes|tb", 1e12},
    {Kind::Data, u"PB|petabyte|petabytes|pb", 1e15},
    {Kind::Data, u"KiB|kibibyte|kibibytes", 1024},
    {Kind::Data, u"MiB|mebibyte|mebibytes", 1048576},
    {Kind::Data, u"GiB|gibibyte|gibibytes", 1073741824},
    {Kind::Data, u"TiB|tebibyte|tebibytes", 1099511627776},
    {Kind::Speed, u"m/s|mps", 1},
    {Kind::Speed, u"km/h|kmh|kph|kmph", 1 / 3.6},
    {Kind::Speed, u"mph|mi/h", 0.44704},
    {Kind::Speed, u"kn|knot|knots", 0.514444444444},
    {Kind::Speed, u"ft/s|fps", 0.3048},
    {Kind::Area, u"cm²|cm2|sq cm", 1e-4},
    {Kind::Area, u"m²|m2|sqm|sq m|square meter|square meters|square metres", 1},
    {Kind::Area, u"km²|km2|sq km", 1e6},
    {Kind::Area, u"ft²|ft2|sqft|sq ft|square feet|square foot", 0.09290304},
    {Kind::Area, u"mi²|mi2|sq mi|square miles", 2589988.110336},
    {Kind::Area, u"ha|hectare|hectares", 1e4},
    {Kind::Area, u"acres|acre", 4046.8564224},
    {Kind::Volume, u"ml|milliliter|milliliters|millilitre|millilitres", 0.001},
    {Kind::Volume, u"l|liter|liters|litre|litres", 1},
    {Kind::Volume, u"m³|m3|cubic meter|cubic meters", 1000},
    {Kind::Volume, u"tsp|teaspoon|teaspoons", 0.00492892159375},
    {Kind::Volume, u"tbsp|tablespoon|tablespoons", 0.01478676478125},
    {Kind::Volume, u"fl oz|floz|fluid ounce|fluid ounces", 0.0295735295625},
    {Kind::Volume, u"cups|cup", 0.2365882365},
    {Kind::Volume, u"pints|pint|pt", 0.473176473},
    {Kind::Volume, u"qt|quart|quarts", 0.946352946},
    {Kind::Volume, u"gal|gallon|gallons", 3.785411784},
    {Kind::Temperature, u"°C|c|celsius", 1, 273.15},
    {Kind::Temperature, u"°F|f|fahrenheit", 5.0 / 9.0, 459.67},
    {Kind::Temperature, u"K|kelvin", 1},
    {Kind::Pressure, u"Pa|pascal|pascals", 1},
    {Kind::Pressure, u"kPa|kilopascal|kilopascals", 1000},
    {Kind::Pressure, u"bar|bars", 1e5},
    {Kind::Pressure, u"psi", 6894.757293168},
    {Kind::Pressure, u"atm", 101325},
    {Kind::Pressure, u"mmHg", 133.322387415},
    {Kind::Energy, u"J|joule|joules", 1},
    {Kind::Energy, u"kJ|kilojoule|kilojoules", 1000},
    {Kind::Energy, u"cal|calorie|calories", 4.184},
    {Kind::Energy, u"kcal|kilocalorie|kilocalories", 4184},
    {Kind::Energy, u"Wh", 3600},
    {Kind::Energy, u"kWh", 3.6e6},
    {Kind::Energy, u"BTU", 1055.05585262},
    {Kind::Power, u"W|watt|watts", 1},
    {Kind::Power, u"kW|kilowatt|kilowatts", 1000},
    {Kind::Power, u"hp|horsepower", 745.699871582},
    {Kind::Angle, u"deg|degree|degrees", 1},
    {Kind::Angle, u"rad|radian|radians", 57.29577951308232},
    {Kind::Angle, u"turns|turn", 360},
    {Kind::Frequency, u"Hz|hertz", 1},
    {Kind::Frequency, u"kHz|kilohertz", 1e3},
    {Kind::Frequency, u"MHz|megahertz", 1e6},
    {Kind::Frequency, u"GHz|gigahertz", 1e9},
});
// NOLINTEND(modernize-use-designated-initializers)

QStringList namesOf(const Unit& unit) {
    return QString::fromUtf16(unit.names).split(u'|');
}

const Unit* findUnit(const QString& name) {
    for (const auto sensitivity : {Qt::CaseSensitive, Qt::CaseInsensitive}) {
        for (const Unit& unit : kUnits) {
            if (namesOf(unit).contains(name, sensitivity)) {
                return &unit;
            }
        }
    }
    return nullptr;
}

// Enough digits to be useful, without the noise of binary fractions.
double rounded(double value) {
    return QString::number(value, 'g', 8).toDouble();
}

bool isUnit(const Unit* unit, const char16_t* name) {
    return unit != nullptr && namesOf(*unit).constFirst() == QStringView(name);
}

// How many base units one of `unit` is, with the user's rem and the pixels per inch asked for.
double unitFactor(const Unit& unit, const AnswerSettings& settings, double pixelsPerInch) {
    constexpr double kInch = 0.0254;
    if (isUnit(&unit, u"px")) {
        return kInch / pixelsPerInch;
    }
    if (isUnit(&unit, u"rem")) {
        return kInch / pixelsPerInch * settings.remPixels;
    }
    return unit.factor;
}

// The seconds in "145 mins", "1h 30m 15s"; nothing when a part is not a time.
std::optional<double> secondsIn(const QString& text) {
    static const QRegularExpression whole(u"^(?:\\d+(?:\\.\\d+)?\\s*[a-z]+\\s*)+$"_s,
                                          QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression part(u"(\\d+(?:\\.\\d+)?)\\s*([a-z]+)"_s,
                                         QRegularExpression::CaseInsensitiveOption);
    if (!whole.match(text).hasMatch()) {
        return std::nullopt;
    }
    double seconds = 0;
    for (const QRegularExpressionMatch& piece : part.globalMatch(text)) {
        QString name = piece.captured(2);
        if (name.compare(u"m", Qt::CaseInsensitive) == 0) {
            name = u"min"_s; // Among times, minutes rather than metres.
        }
        const Unit* unit = findUnit(name);
        if (unit == nullptr || unit->kind != Kind::Time) {
            return std::nullopt;
        }
        seconds += piece.captured(1).toDouble() * unit->factor;
    }
    return seconds;
}

// "145 mins to timespan", "90 seconds to mixed": a time in days, hours, minutes and seconds.
QList<Answer> spanAnswers(const QString& query) {
    static const QRegularExpression pattern(
        u"^(.+?)\\s+(?:to|in|into|as)\\s+(?:timespan|time\\s+span|mixed|hms|hours\\s+and\\s+minutes)$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.match(query);
    const auto seconds = match.hasMatch() ? secondsIn(match.captured(1)) : std::nullopt;
    if (!seconds) {
        return {};
    }
    const QString text = timeSpan(*seconds);
    return {{.text = text, .detail = match.captured(1), .copy = text}};
}

// "1 TB at 100 Mbps", "4 GB over 20 MB/s": how long a download or copy takes.
QList<Answer> transferAnswers(const QString& query) {
    static const QRegularExpression pattern(
        u"^(.+?)\\s*([a-z]+)\\s+(?:at|over|with|on)\\s+(\\d[\\d,]*(?:\\.\\d+)?)\\s*([a-z]+?)(?:ps|/s)$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.match(query);
    if (!match.hasMatch()) {
        return {};
    }
    const Unit* size = findUnit(match.captured(2));
    const Unit* speed = findUnit(match.captured(4));
    const auto amount = calculate(match.captured(1));
    const double rate = QString(match.captured(3)).remove(u',').toDouble();
    if (size == nullptr || speed == nullptr || size->kind != Kind::Data ||
        speed->kind != Kind::Data || !amount || rate <= 0) {
        return {};
    }
    const double seconds = *amount * size->factor / (rate * speed->factor);
    const QString text = timeSpan(seconds);
    return {{.text = text,
             .detail = u"%1 %2 at %3 %4/s"_s.arg(formatGrouped(*amount), match.captured(2),
                                                 match.captured(3), match.captured(4)),
             .copy = text}};
}

// "1.75 as fraction": 7/4, and 1 3/4.
QList<Answer> fractionAnswers(const QString& query) {
    static const QRegularExpression pattern(
        u"^(.+?)\\s+(?:to|in|into|as)\\s+(?:an?\\s+)?fractions?$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.match(query);
    const auto value = match.hasMatch() ? calculate(match.captured(1)) : std::nullopt;
    constexpr double kLargest = 1e12;
    if (!value || std::abs(*value) > kLargest) {
        return {};
    }
    // Continued fractions: the closest with a denominator up to 10,000.
    constexpr qint64 kMostBelow = 10000;
    constexpr int kSteps = 64;
    const double size = std::abs(*value);
    qint64 top = 1;
    qint64 bottom = 0;
    qint64 lastTop = 0;
    qint64 lastBottom = 1;
    double rest = size;
    for (int step = 0; step < kSteps; ++step) {
        const auto whole = static_cast<qint64>(std::floor(rest));
        const qint64 nextBottom = (whole * bottom) + lastBottom;
        if (nextBottom > kMostBelow) {
            break;
        }
        const qint64 nextTop = (whole * top) + lastTop;
        lastTop = top;
        lastBottom = bottom;
        top = nextTop;
        bottom = nextBottom;
        const double left = rest - static_cast<double>(whole);
        if (left < 1e-12 ||
            std::abs((static_cast<double>(top) / static_cast<double>(bottom)) - size) < 1e-12) {
            break;
        }
        rest = 1 / left;
    }
    if (bottom == 0) {
        return {};
    }
    const QString sign = *value < 0 ? u"-"_s : QString();
    const bool exact =
        std::abs((static_cast<double>(top) / static_cast<double>(bottom)) - size) < 1e-9;
    const QString detail = (exact ? QString() : u"About, "_s) + match.captured(1);
    const QString fraction = sign + u"%1/%2"_s.arg(top).arg(bottom);
    QList<Answer> result{{.text = fraction, .detail = detail, .copy = fraction}};
    if (top > bottom && bottom > 1) {
        const QString mixed = sign + u"%1 %2/%3"_s.arg(top / bottom).arg(top % bottom).arg(bottom);
        result.append({.text = mixed, .detail = u"Mixed number"_s, .copy = mixed});
    }
    return result;
}

QList<Answer> baseAnswers(const QString& query) {
    static const QRegularExpression pattern(
        u"^(.+?)\\s+(?:to|in|into|as)\\s+(hex|hexadecimal|bin|binary|oct|octal|dec|decimal|base\\s*(\\d{1,2}))$"_s,
        QRegularExpression::CaseInsensitiveOption);
    constexpr double kMaxInteger = 9007199254740992; // 2^53: doubles hold every integer up to it.
    const auto match = pattern.match(query);
    const auto value = match.hasMatch() ? calculate(match.captured(1)) : std::nullopt;
    if (!value || *value < 0 || *value > kMaxInteger || *value != std::floor(*value)) {
        return {};
    }
    const auto number = static_cast<quint64>(*value);
    const QString base = match.captured(2).toLower().first(3);
    QString text = QString::number(number);
    constexpr int kMostDigits = 36; // 0 to 9 and a to z.
    if (const int other = match.captured(3).toInt(); base == u"bas") {
        if (other < 2 || other > kMostDigits) {
            return {};
        }
        text = QString::number(number, other).toUpper();
    } else if (base == u"hex") {
        text = u"0x"_s + QString::number(number, 16).toUpper();
    } else if (base == u"bin") {
        text = u"0b"_s + QString::number(number, 2);
    } else if (base == u"oct") {
        text = u"0o"_s + QString::number(number, 8);
    }
    return {{.text = text, .detail = match.captured(1), .copy = text}};
}

// "1 hour 20 min in min", "1h 30m to seconds": the times added up.
QList<Answer> durationAnswers(const QString& query) {
    static const QRegularExpression whole(
        u"^((?:\\d+(?:\\.\\d+)?\\s*[a-z]+\\s*){2,})\\s*(?:to|in|into|as)\\s+([a-z ]+)$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const auto match = whole.match(query);
    const Unit* to = match.hasMatch() ? findUnit(match.captured(2)) : nullptr;
    const auto seconds = to != nullptr && to->kind == Kind::Time
                             ? secondsIn(match.captured(1).trimmed())
                             : std::nullopt;
    if (!seconds) {
        return {};
    }
    const double result = rounded(*seconds / to->factor);
    const QString unit = namesOf(*to).constFirst();
    return {{.text = formatGrouped(result) + u' ' + unit,
             .detail = match.captured(1).simplified(),
             .copy = formatNumber(result) + u' ' + unit}};
}

} // namespace

QString timeSpan(double seconds) {
    constexpr qint64 kMinute = 60;
    constexpr qint64 kHour = 3600;
    constexpr qint64 kDay = 86400;
    if (!std::isfinite(seconds) || std::abs(seconds) > 1e15) {
        return {};
    }
    auto left = static_cast<qint64>(std::llround(std::abs(seconds)));
    QStringList parts;
    for (const auto& [size, name] : {std::pair{kDay, u"d"}, std::pair{kHour, u"h"},
                                     std::pair{kMinute, u"min"}, std::pair{qint64{1}, u"s"}}) {
        if (left >= size) {
            parts.append(u"%1 %2"_s.arg(left / size).arg(QStringView(name)));
            left %= size;
        }
    }
    if (parts.isEmpty()) {
        return seconds == 0 ? u"0 s"_s : u"%1 s"_s.arg(formatNumber(rounded(seconds)));
    }
    return (seconds < 0 ? u"-"_s : QString()) + parts.join(u' ');
}

QList<Answer> unitAnswers(const QString& query, const AnswerSettings& settings) {
    for (QList<Answer> found : {baseAnswers(query), fractionAnswers(query), spanAnswers(query),
                                durationAnswers(query), transferAnswers(query)}) {
        if (!found.isEmpty()) {
            return found;
        }
    }
    // "2 in in px at 72 ppi".
    static const QRegularExpression density(u"\\s+at\\s+(\\d+(?:\\.\\d+)?)\\s*(?:ppi|dpi)$"_s,
                                            QRegularExpression::CaseInsensitiveOption);
    constexpr double kCssPixels = 96;
    double pixelsPerInch = kCssPixels;
    QString text = query;
    if (const auto found = density.match(text); found.hasMatch()) {
        pixelsPerInch = found.captured(1).toDouble();
        text.truncate(found.capturedStart());
        if (pixelsPerInch <= 0) {
            return {};
        }
    }
    static const QRegularExpression pattern(
        u"^(.+?)\\s*([a-z°][a-z0-9°²³/ ]*?)\\s+(to|in|into|as)\\s+([a-z°][a-z0-9°²³/ ]*)$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.match(text);
    if (!match.hasMatch()) {
        return {};
    }
    const Unit* from = findUnit(match.captured(2));
    const Unit* to = findUnit(match.captured(4));
    const auto value = calculate(match.captured(1));
    if (from == nullptr || to == nullptr || from->kind != to->kind || !value) {
        return {};
    }
    const double result =
        rounded(((*value + from->offset) * unitFactor(*from, settings, pixelsPerInch) /
                 unitFactor(*to, settings, pixelsPerInch)) -
                to->offset);
    const QString unit = namesOf(*to).constFirst();
    const QString rest = query.sliced(text.size());
    return {{.text = formatGrouped(result) + u' ' + unit,
             .detail = formatGrouped(*value) + u' ' + namesOf(*from).constFirst() + rest,
             .copy = formatNumber(result) + u' ' + unit,
             .swap = match.captured(1) + u' ' + match.captured(4) + u' ' + match.captured(3) +
                     u' ' + match.captured(2) + rest}};
}

} // namespace daylayer::core
