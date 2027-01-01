// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QString>

#include <optional>

namespace daylayer::core {

struct Reminder {
    QDateTime at;
    QString text; // May be empty, for a timer.
};

// Reads "timer 10m tea", "remind me in 2 hours to call", "remind me to call at 5pm",
// "remind me tomorrow at 9:30 to call", "remind me on friday at 9 to call" and "alarm 7:15". Empty
// for anything else.
[[nodiscard]] std::optional<Reminder> parseReminder(const QString& query, const QDateTime& now);

// The first time that a text speaks of, as parseReminder() reads it: "Saturday at 8:00" of "We
// leave on Saturday at eight." Empty if there is none, or if it is over.
[[nodiscard]] QString timeIn(const QString& text, const QDateTime& now);

} // namespace daylayer::core
