// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

namespace daylayer::core {

// When an automation runs (AI-135).
struct Schedule {
    QString kind = QStringLiteral("daily"); // "once", "hourly", "daily" or "cron".
    QDateTime once;                         // For "once".
    int hours = 1;                          // For "hourly": every so many, on the hour.
    QTime at;                               // For "daily".
    QList<int> days;                        // For "daily": 1 Monday to 7 Sunday; none is every day.
    QString cron{};                         // For "cron": as cronIn() reads it.

    bool operator==(const Schedule&) const = default;
};

// The first time after `after`; invalid when there is none.
[[nodiscard]] QDateTime nextRun(const Schedule& schedule, const QDateTime& after);
// Whether it should run now, when it last ran (or was made) at `last`. However many runs were
// missed since then, it is one.
[[nodiscard]] bool isDue(const Schedule& schedule, const QDateTime& last, const QDateTime& now);

} // namespace daylayer::core
