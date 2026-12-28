// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/calendar/ical.h"

#include <QDateTime>
#include <QList>
#include <QString>

#include <optional>

namespace daylayer::core {

// An event still to be made (CMD-066).
struct NewEvent {
    QString title;
    QDateTime start;
    QDateTime end;
    bool allDay = false;
    QStringList guests = {}; // E-mail addresses (CMD-142).
    QString location = {};
    QString notes = {};
};

// Reads "Lunch with Sam tomorrow 13:00", "review on friday at 3pm for 30 min", "call 10:00-10:30"
// and "holiday 25 dec" (a whole day). An hour long unless it says otherwise. Empty when it names
// neither a day nor a time, or no title. More comes after semicolons: e-mail addresses are the
// guests, "notes: ..." the notes and anything else the place, as in
// "Lunch tomorrow 13:00; Cafe Roma; sam@example.com; notes: bring the plan".
[[nodiscard]] std::optional<NewEvent> parseNewEvent(const QString& text, const QDateTime& now);

// The start and end of a form: "tomorrow 13:00" and "14:30", or days alone for whole ones. Without
// an end it lasts an hour, or that day. Empty when one of them says something else, or the end is
// not after the start.
[[nodiscard]] std::optional<NewEvent> eventBetween(const QString& start, const QString& end,
                                                   const QDateTime& now);

// It as iCalendar text: one VEVENT, without the VCALENDAR around it.
[[nodiscard]] QString eventText(const NewEvent& event, const QString& uid, const QDateTime& now);

// The times free of events from `now` on, on the next `days` weekdays, between `opens` and
// `closes`. Whole-day events do not count. Gaps under half an hour are left out.
struct FreeTime {
    QDateTime start;
    QDateTime end;
};
[[nodiscard]] QList<FreeTime> freeTimes(const QList<CalendarEvent>& events, const QDateTime& now,
                                        int days, QTime opens, QTime closes);

// The words about a meeting in the top bar: "Stand-up in 12 min", "Stand-up now", or without its
// title "Meeting in 12 min". Titles come from others: one line, and cut (NOT-081).
[[nodiscard]] QString meetingWords(const QString& title, const QDateTime& start,
                                   const QDateTime& now);

} // namespace daylayer::core
