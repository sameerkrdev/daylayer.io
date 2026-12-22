// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/calendar/ical.h"

#include <QTest>
#include <QTimeZone>

using daylayer::core::CalendarEvent;
using daylayer::core::eventsIn;
using daylayer::core::meetingLinkIn;

using namespace Qt::StringLiterals;

namespace {

QTimeZone india() {
    return QTimeZone("Asia/Kolkata");
}

QDateTime at(int month, int day, int hour, int minute = 0) {
    return {QDate(2026, month, day), QTime(hour, minute), india()};
}

QString calendarWith(const QString& lines) {
    return u"BEGIN:VCALENDAR\r\nBEGIN:VEVENT\r\nUID:one\r\n"_s + lines +
           u"\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n"_s;
}

// The starts of the events found, in India's time, as "MM-dd HH:mm".
QStringList startsOf(const QList<CalendarEvent>& events) {
    QStringList result;
    for (const CalendarEvent& one : events) {
        result.append(one.start.toTimeZone(india()).toString(u"MM-dd HH:mm"_s));
    }
    return result;
}

} // namespace

class TestCalendar : public QObject {
    Q_OBJECT

private slots:
    static void readsOneEvent() {
        const QList<CalendarEvent> found = eventsIn(
            calendarWith(
                u"SUMMARY:Design review\\, round 2\r\nDTSTART:20261222T043000Z\r\n"
                "DTEND:20261222T053000Z\r\nLOCATION:Room 4\r\nDESCRIPTION:Join: https://meet"
                ".google.com/abc-defg-hij\\nor call"_s),
            at(12, 22, 0), at(12, 23, 0));
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.first().summary, u"Design review, round 2"_s);
        QCOMPARE(found.first().start, at(12, 22, 10));
        QCOMPARE(found.first().end, at(12, 22, 11));
        QCOMPARE(found.first().location, u"Room 4"_s);
        // The description was folded inside the link.
        QCOMPARE(found.first().link, u"https://meet.google.com/abc-defg-hij"_s);
        QVERIFY(eventsIn(calendarWith(u"DTSTART:20261222T043000Z"_s), at(12, 23, 0), at(12, 24, 0))
                    .isEmpty());
    }

    static void keepsTimeZonesAndWholeDays() {
        const QString zoned = calendarWith(
            u"DTSTART;TZID=/freeassociation.sourceforge.net/Europe/Berlin:20261222T090000\r\n"
            "DURATION:PT45M"_s);
        const QList<CalendarEvent> found = eventsIn(zoned, at(12, 22, 0), at(12, 23, 0));
        QCOMPARE(startsOf(found), QStringList{u"12-22 13:30"_s});
        QCOMPARE(found.first().start.secsTo(found.first().end), 45 * 60);
        const QList<CalendarEvent> day =
            eventsIn(calendarWith(u"DTSTART;VALUE=DATE:20261225\r\nDTEND;VALUE=DATE:20261226"_s),
                     QDateTime(QDate(2026, 12, 25), QTime(12, 0)),
                     QDateTime(QDate(2026, 12, 25), QTime(13, 0)));
        QCOMPARE(day.size(), 1);
        QVERIFY(day.first().allDay);
    }

    static void repeatsWeekly() {
        // Monday, Wednesday and Friday at 10:00, six times, the Wednesday of the 23rd left out.
        const QString ics = calendarWith(
            u"DTSTART;TZID=Asia/Kolkata:20261214T100000\r\nDTEND;TZID=Asia/"
            u"Kolkata:20261214T101500\r\n"
            "RRULE:FREQ=WEEKLY;BYDAY=MO,WE,FR;COUNT=6\r\nEXDATE;TZID=Asia/Kolkata:20261223T100000"_s);
        QCOMPARE(startsOf(eventsIn(ics, at(12, 1, 0), at(12, 31, 0))),
                 QStringList({u"12-14 10:00"_s, u"12-16 10:00"_s, u"12-18 10:00"_s,
                              u"12-21 10:00"_s, u"12-25 10:00"_s}));
    }

    static void repeatsDailyMonthlyAndYearly() {
        QCOMPARE(
            startsOf(eventsIn(calendarWith(u"DTSTART;TZID=Asia/Kolkata:20261201T090000\r\n"
                                           "RRULE:FREQ=DAILY;INTERVAL=2;UNTIL=20261207T235959Z"_s),
                              at(12, 1, 0), at(12, 31, 0))),
            QStringList({u"12-01 09:00"_s, u"12-03 09:00"_s, u"12-05 09:00"_s, u"12-07 09:00"_s}));
        // The last Friday of every month.
        QCOMPARE(startsOf(eventsIn(calendarWith(u"DTSTART;TZID=Asia/Kolkata:20261030T170000\r\n"
                                                "RRULE:FREQ=MONTHLY;BYDAY=-1FR"_s),
                                   at(11, 1, 0), at(12, 31, 0))),
                 QStringList({u"11-27 17:00"_s, u"12-25 17:00"_s}));
        QCOMPARE(
            startsOf(eventsIn(calendarWith(u"DTSTART;VALUE=DATE:20101222\r\nRRULE:FREQ=YEARLY"_s),
                              at(12, 1, 0), at(12, 31, 0))),
            QStringList{u"12-22 00:00"_s});
        // Weekdays only.
        QCOMPARE(eventsIn(calendarWith(u"DTSTART;TZID=Asia/Kolkata:20261201T093000\r\n"
                                       "RRULE:FREQ=DAILY;BYDAY=MO,TU,WE,TH,FR"_s),
                          at(12, 19, 0), at(12, 22, 0))
                     .size(),
                 1); // Monday the 21st.
    }

    static void movesAndCancels() {
        const QString ics =
            u"BEGIN:VCALENDAR\r\n"
            "BEGIN:VEVENT\r\nUID:standup\r\nDTSTART:20261221T043000Z\r\nDURATION:PT15M\r\n"
            "RRULE:FREQ=DAILY;COUNT=3\r\nBEGIN:VALARM\r\nTRIGGER:-PT5M\r\nEND:VALARM\r\nEND:"
            "VEVENT\r\n"
            "BEGIN:VEVENT\r\nUID:standup\r\nRECURRENCE-ID:20261222T043000Z\r\n"
            "DTSTART:20261222T063000Z\r\nDURATION:PT15M\r\nSUMMARY:Moved\r\nEND:VEVENT\r\n"
            "BEGIN:VEVENT\r\nUID:gone\r\nSTATUS:CANCELLED\r\nDTSTART:20261222T050000Z\r\n"
            "END:VEVENT\r\nEND:VCALENDAR\r\n"_s;
        const QList<CalendarEvent> found = eventsIn(ics, at(12, 21, 0), at(12, 24, 0));
        QCOMPARE(startsOf(found),
                 QStringList({u"12-21 10:00"_s, u"12-22 12:00"_s, u"12-23 10:00"_s}));
        QCOMPARE(found.at(1).summary, u"Moved"_s);
    }

    static void findsMeetingLinks() {
        QCOMPARE(meetingLinkIn(u"Zoom: <https://us02web.zoom.us/j/8123?pwd=x>."_s),
                 u"https://us02web.zoom.us/j/8123?pwd=x"_s);
        QCOMPARE(meetingLinkIn(u"see https://example.com then https://teams.microsoft.com/l/"
                               "meetup-join/19%3a1"_s),
                 u"https://teams.microsoft.com/l/meetup-join/19%3a1"_s);
        QVERIFY(meetingLinkIn(u"https://evil-zoom.us.example.com/j/1 http://meet.google.com/x"_s)
                    .isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestCalendar)
#include "test_calendar.moc"
