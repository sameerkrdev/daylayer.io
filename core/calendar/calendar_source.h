// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <optional>

namespace daylayer::core {

// A calendar that GNOME has, of an online account or on this computer (CMD-060).
struct CalendarSource {
    QString id;
    QString name;
    QString color;        // "#62a0ea", or empty.
    bool shown = true;    // Whether the user shows it in GNOME.
    bool writable = true; // False for the kinds that are only read, such as birthdays.
};

// Reads the key file that Evolution's data server keeps for each source. Empty for one that is
// turned off or no calendar, such as an address book.
[[nodiscard]] std::optional<CalendarSource> calendarSource(const QString& id, const QString& data);

} // namespace daylayer::core
