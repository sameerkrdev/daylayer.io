// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>

#include <optional>

// Sunrise and sunset, worked out here from a place the user typed (SYS-113): no location service.
namespace daylayer::core {

struct Place {
    double latitude = 0;
    double longitude = 0;
};

// "52.5, 13.4", or a city as the time zones know it, "Berlin" or "New York". `zones` is the
// system's zone.tab.
[[nodiscard]] std::optional<Place> placeFrom(const QString& typed, const QByteArray& zones);

// Whether the sun is down, with the usual allowance for its size and the air. Right to a few
// minutes; near the poles it may stay the same for weeks.
[[nodiscard]] bool isSunDown(const QDateTime& when, const Place& place);
// When that next changes, to the minute, or a day later if it does not.
[[nodiscard]] QDateTime nextSunChange(const QDateTime& now, const Place& place);

} // namespace daylayer::core
