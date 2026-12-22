// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// One occurrence of a calendar event (CMD-029).
struct CalendarEvent {
    QString uid;
    QString summary;
    QString location;
    QDateTime start;
    QDateTime end;
    bool allDay = false;
    QString link; // Where to join its online meeting; empty when it has none.
    QString notes;
    QStringList attendees; // E-mail addresses, rooms left out.
    QString calendar;      // Its calendar's name; whoever read the text fills it in.
};

// The events in iCalendar text (RFC 5545) that overlap [from, to), sorted by start. Repeating
// events are expanded: FREQ DAILY, WEEKLY, MONTHLY and YEARLY with INTERVAL, COUNT, UNTIL, BYDAY
// and BYMONTHDAY, minus EXDATE and moved occurrences (RECURRENCE-ID). Cancelled events are left
// out. Times keep their TZID; floating times are local.
[[nodiscard]] QList<CalendarEvent> eventsIn(const QString& ics, const QDateTime& from,
                                            const QDateTime& to);

// The first address of a known meeting service (Meet, Zoom, Teams, Webex, Jitsi, Whereby...) in
// `text`; empty when there is none.
[[nodiscard]] QString meetingLinkIn(const QString& text);

} // namespace daylayer::core
