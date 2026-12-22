// SPDX-License-Identifier: GPL-3.0-or-later
#include "sun.h"

#include <QRegularExpression>
#include <QStringList>

#include <cmath>
#include <numbers>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

double radians(double degrees) {
    return degrees * std::numbers::pi / 180;
}

// The sun's height over the horizon in degrees, after the low-precision formulas of the
// Astronomical Almanac.
double sunHeight(const QDateTime& when, const Place& place) {
    constexpr qint64 k2000 = 946'728'000; // 1 January 2000, 12:00 UTC.
    const double days = static_cast<double>(when.toSecsSinceEpoch() - k2000) / 86400;
    const double anomaly = radians(357.529 + (0.98560028 * days));
    const double longitude = radians(280.459 + (0.98564736 * days) + (1.915 * std::sin(anomaly)) +
                                     (0.020 * std::sin(2 * anomaly)));
    const double tilt = radians(23.439 - (0.00000036 * days));
    const double ascension = std::atan2(std::cos(tilt) * std::sin(longitude), std::cos(longitude));
    const double declination = std::asin(std::sin(tilt) * std::sin(longitude));
    const double turned = radians(280.46061837 + (360.98564736629 * days) + place.longitude);
    const double latitude = radians(place.latitude);
    return std::asin((std::sin(latitude) * std::sin(declination)) +
                     (std::cos(latitude) * std::cos(declination) * std::cos(turned - ascension))) *
           180 / std::numbers::pi;
}

// "+5230" or "-0740023": degrees, minutes and perhaps seconds.
double degreesOf(const QString& text, qsizetype digits) {
    const double degrees = text.sliced(1, digits).toDouble();
    const double minutes = text.sliced(1 + digits, 2).toDouble();
    const double seconds = text.sliced(3 + digits).toDouble();
    return (text.startsWith(u'-') ? -1 : 1) * (degrees + (minutes / 60) + (seconds / 3600));
}

} // namespace

std::optional<Place> placeFrom(const QString& typed, const QByteArray& zones) {
    static const QRegularExpression numbers(
        u"\\A\\s*(-?\\d{1,2}(?:\\.\\d+)?)\\s*[,; ]\\s*(-?\\d{1,3}(?:\\.\\d+)?)\\s*\\z"_s);
    const QRegularExpressionMatch match = numbers.match(typed);
    if (match.hasMatch()) {
        const Place place{.latitude = match.captured(1).toDouble(),
                          .longitude = match.captured(2).toDouble()};
        return std::abs(place.latitude) <= 90 && std::abs(place.longitude) <= 180
                   ? std::optional(place)
                   : std::nullopt;
    }
    static const QRegularExpression spot(u"\\A([+-]\\d{4}(?:\\d{2})?)([+-]\\d{5}(?:\\d{2})?)\\z"_s);
    const QString wanted = typed.simplified();
    const QStringList lines = QString::fromUtf8(zones).split(u'\n');
    for (const QString& line : lines) {
        const QStringList fields = line.split(u'\t');
        if (line.startsWith(u'#') || fields.size() < 3) {
            continue;
        }
        const QString city = fields.at(2).trimmed().section(u'/', -1).replace(u'_', u' ');
        const QRegularExpressionMatch found = spot.match(fields.at(1));
        if (found.hasMatch() && city.compare(wanted, Qt::CaseInsensitive) == 0) {
            return Place{.latitude = degreesOf(found.captured(1), 2),
                         .longitude = degreesOf(found.captured(2), 3)};
        }
    }
    return std::nullopt;
}

bool isSunDown(const QDateTime& when, const Place& place) {
    constexpr double kHorizon = -0.833;
    return sunHeight(when, place) < kHorizon;
}

QDateTime nextSunChange(const QDateTime& now, const Place& place) {
    constexpr int kDay = 24 * 60;
    const bool down = isSunDown(now, place);
    for (int minute = 1; minute < kDay; ++minute) {
        const QDateTime then = now.addSecs(qint64{minute} * 60);
        if (isSunDown(then, place) != down) {
            return then;
        }
    }
    return now.addDays(1);
}

} // namespace daylayer::core
