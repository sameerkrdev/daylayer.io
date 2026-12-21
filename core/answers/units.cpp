// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/answers.h"
#include "core/answers/calculator.h"

#include <QRegularExpression>
#include <QStringList>

#include <array>
#include <cmath>
#include <cstdint>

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
    // CSS: 96 pixels to the inch, 16 to the rem.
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

QList<Answer> baseAnswers(const QString& query) {
    static const QRegularExpression pattern(
        u"^(.+?)\\s+(?:to|in|into|as)\\s+(hex|hexadecimal|bin|binary|oct|octal|dec|decimal)$"_s,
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
    if (base == u"hex") {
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
        u"^((?:\\d+(?:\\.\\d+)?\\s*[a-z]+\\s*){2,})\\s*(?:to|in|into|as)\\s+([a-z]+)$"_s,
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression part(u"(\\d+(?:\\.\\d+)?)\\s*([a-z]+)"_s,
                                         QRegularExpression::CaseInsensitiveOption);
    const auto match = whole.match(query);
    const Unit* to = match.hasMatch() ? findUnit(match.captured(2)) : nullptr;
    if (to == nullptr || to->kind != Kind::Time) {
        return {};
    }
    double seconds = 0;
    QStringList parts;
    for (const QRegularExpressionMatch& piece : part.globalMatch(match.captured(1))) {
        QString name = piece.captured(2);
        if (name.compare(u"m", Qt::CaseInsensitive) == 0) {
            name = u"min"_s; // Among times, minutes rather than metres.
        }
        const Unit* unit = findUnit(name);
        if (unit == nullptr || unit->kind != Kind::Time) {
            return {};
        }
        seconds += piece.captured(1).toDouble() * unit->factor;
        parts.append(piece.captured(1) + u' ' + namesOf(*unit).constFirst());
    }
    const double result = rounded(seconds / to->factor);
    const QString unit = namesOf(*to).constFirst();
    return {{.text = formatGrouped(result) + u' ' + unit,
             .detail = parts.join(u' '),
             .copy = formatNumber(result) + u' ' + unit}};
}

} // namespace

QList<Answer> unitAnswers(const QString& query) {
    if (QList<Answer> bases = baseAnswers(query); !bases.isEmpty()) {
        return bases;
    }
    if (QList<Answer> times = durationAnswers(query); !times.isEmpty()) {
        return times;
    }
    static const QRegularExpression pattern(
        u"^(.+?)\\s*([a-z°][a-z0-9°²³/ ]*?)\\s+(?:to|in|into|as)\\s+([a-z°][a-z0-9°²³/ ]*)$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.match(query);
    if (!match.hasMatch()) {
        return {};
    }
    const Unit* from = findUnit(match.captured(2));
    const Unit* to = findUnit(match.captured(3));
    const auto value = calculate(match.captured(1));
    if (from == nullptr || to == nullptr || from->kind != to->kind || !value) {
        return {};
    }
    const double result =
        rounded(((*value + from->offset) * from->factor / to->factor) - to->offset);
    const QString unit = namesOf(*to).constFirst();
    return {{.text = formatGrouped(result) + u' ' + unit,
             .detail = formatGrouped(*value) + u' ' + namesOf(*from).constFirst(),
             .copy = formatNumber(result) + u' ' + unit}};
}

} // namespace daylayer::core
