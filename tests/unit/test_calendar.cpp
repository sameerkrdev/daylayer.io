// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/calendar/calendar_source.h"
#include "core/calendar/ical.h"
#include "core/calendar/planning.h"

#include <QTest>
#include <QTimeZone>

using daylayer::core::CalendarEvent;
using daylayer::core::CalendarSource;
using daylayer::core::calendarSource;
using daylayer::core::eventsIn;
using daylayer::core::eventText;
using daylayer::core::freeTimes;
using daylayer::core::meetingLinkIn;
using daylayer::core::meetingWords;
using daylayer::core::NewEvent;
using daylayer::core::parseNewEvent;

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

// The starts of the events found as "MM-dd HH:mm", in India's time. Whole days have none: they
// start at midnight wherever the computer is.
QStringList startsOf(const QList<CalendarEvent>& events) {
    QStringList result;
    for (const CalendarEvent& one : events) {
        const QDateTime start = one.allDay ? one.start : one.start.toTimeZone(india());
        result.append(start.toString(u"MM-dd HH:mm"_s));
    }
    return result;
}

} // namespace

class TestCalendar : public QObject {
    Q_OBJECT

private slots:
    static void namesTheNextMeeting() {
        const QDateTime now(QDate(2026, 12, 22), QTime(10, 0));
        QCOMPARE(meetingWords(u"Stand-up"_s, now.addSecs(700), now), u"Stand-up in 12 min"_s);
        QCOMPARE(meetingWords(u"Two\nlines"_s, now.addSecs(-5), now), u"Two lines now"_s);
        const QString cut = meetingWords(QString(100, u'x'), now, now);
        QCOMPARE(cut.size(), 32 + 4);
    }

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

    static void readsAttendees() {
        const QList<CalendarEvent> found = eventsIn(
            calendarWith(
                u"DTSTART:20261222T043000Z\r\nATTENDEE;CN=\"A: B\":mailto:a@example.com\r\n"
                "ATTENDEE;CUTYPE=ROOM:mailto:room@example.com\r\n"
                "ATTENDEE:mailto:x@example.com?bcc=evil@example.com\r\n"
                "ATTENDEE:MAILTO:A@example.com\r\nDESCRIPTION:Bring\\nnotes"_s),
            at(12, 22, 0), at(12, 23, 0));
        QCOMPARE(found.first().attendees, QStringList{u"a@example.com"_s});
        QCOMPARE(found.first().notes, u"Bring\nnotes"_s);
    }

    static void readsCalendarSources() {
        const auto source = calendarSource(
            u"abc"_s, u"[Data Source]\nDisplayName=Work\nDisplayName[de]=Arbeit\nEnabled=true\n\n"
                      "[Calendar]\nBackendName=caldav\nColor=#62a0ea\nSelected=false\n"_s);
        QVERIFY(source.has_value());
        const CalendarSource work = source.value_or(CalendarSource{});
        QCOMPARE(work.name, u"Work"_s);
        QCOMPARE(work.color, u"#62a0ea"_s);
        QVERIFY(!work.shown);
        QVERIFY(work.writable);
        const auto birthdays =
            calendarSource(u"b"_s, u"[Data Source]\n[Calendar]\nBackendName=contacts"_s);
        QVERIFY(birthdays && birthdays->shown && !birthdays->writable);
        QVERIFY(!calendarSource(u"c"_s, u"[Data Source]\nEnabled=false\n[Calendar]"_s));
        QVERIFY(!calendarSource(u"d"_s, u"[Data Source]\n[Address Book]"_s));
    }

    static void readsNewEvents_data() {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected"); // Title, start and end; empty for no event.
        // Now is Tuesday 2026-12-22, 12:00.
        QTest::newRow("tomorrow") << u"Lunch with Sam tomorrow 13:00"_s
                                  << u"Lunch with Sam|2026-12-23 13:00|2026-12-23 14:00"_s;
        QTest::newRow("weekday") << u"review on friday at 3pm for 30 min"_s
                                 << u"review|2026-12-25 15:00|2026-12-25 15:30"_s;
        QTest::newRow("same weekday")
            << u"sync tuesday 9:00"_s << u"sync|2026-12-29 09:00|2026-12-29 10:00"_s;
        QTest::newRow("range") << u"call 14:00-14:45"_s
                               << u"call|2026-12-22 14:00|2026-12-22 14:45"_s;
        QTest::newRow("past midnight")
            << u"party 31 dec 10pm to 1am"_s << u"party|2026-12-31 22:00|2027-01-01 01:00"_s;
        QTest::newRow("gone today")
            << u"standup at 9"_s << u"standup|2026-12-23 09:00|2026-12-23 10:00"_s;
        QTest::newRow("whole day")
            << u"holiday 5 jan"_s << u"holiday|2027-01-05 00:00|2027-01-06 00:00"_s;
        QTest::newRow("title keeps numbers") << u"Plan 9 demo 2026-12-24 at 10"_s
                                             << u"Plan 9 demo|2026-12-24 10:00|2026-12-24 11:00"_s;
        QTest::newRow("no time") << u"lunch with 2 friends"_s << QString();
        QTest::newRow("no title") << u"tomorrow at 10"_s << QString();
        QTest::newRow("no such time") << u"lunch at 25:00"_s << QString();
    }
    static void readsNewEvents() {
        QFETCH(const QString, text);
        QFETCH(const QString, expected);
        const auto event = parseNewEvent(text, QDateTime(QDate(2026, 12, 22), QTime(12, 0)));
        const QString format = u"yyyy-MM-dd HH:mm"_s;
        QString found;
        if (event) {
            found = event->title + u'|' + event->start.toString(format) + u'|' +
                    event->end.toString(format);
        }
        QCOMPARE(found, expected);
    }

    static void readsAStartAndAnEnd() {
        const QDateTime now(QDate(2026, 12, 22), QTime(12, 0)); // A Tuesday.
        const auto read = [&now](const QString& start, const QString& end) {
            const auto event = daylayer::core::eventBetween(start, end, now);
            const QString format = u"yyyy-MM-dd HH:mm"_s;
            return event ? event->start.toString(format) + u'|' + event->end.toString(format)
                         : QString();
        };
        QCOMPARE(read(u"tomorrow 13:00"_s, u"14:30"_s), u"2026-12-23 13:00|2026-12-23 14:30"_s);
        QCOMPARE(read(u"2026-12-25 14:00"_s, {}), u"2026-12-25 14:00|2026-12-25 15:00"_s);
        QCOMPARE(read(u"2026-12-25 23:00"_s, u"01:00"_s), u"2026-12-25 23:00|2026-12-26 01:00"_s);
        QCOMPARE(read(u"25 dec"_s, u"27 dec"_s), u"2026-12-25 00:00|2026-12-28 00:00"_s);
        QCOMPARE(read(u"25 dec"_s, u"14:00"_s), QString());
        QCOMPARE(read(u"tomorrow 13:00"_s, u"2026-12-22 14:00"_s), QString());
        QCOMPARE(read(u"lunch 13:00"_s, {}), QString());
        QCOMPARE(read({}, {}), QString());
    }

    static void writesWhatItReads() {
        const QDateTime now(QDate(2026, 12, 22), QTime(12, 0));
        const NewEvent event{.title = u"Tea; cake, and\\or END:VEVENT"_s,
                             .start = now.addSecs(3600),
                             .end = now.addSecs(7200),
                             .guests = {u"sam@example.com"_s},
                             .location = u"Cafe; Roma"_s,
                             .notes = u"line one\nEND:VEVENT"_s};
        const QList<CalendarEvent> found =
            eventsIn(eventText(event, u"id-1"_s, now), now, now.addDays(1));
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.first().summary, event.title);
        QCOMPARE(found.first().uid, u"id-1"_s);
        QCOMPARE(found.first().start, event.start);
        QCOMPARE(found.first().end, event.end);
        QCOMPARE(found.first().location, event.location);
        QCOMPARE(found.first().notes, event.notes);
        QCOMPARE(found.first().attendees, event.guests);
    }

    static void readsGuestsPlaceAndNotes() {
        const QDateTime now(QDate(2026, 12, 22), QTime(12, 0));
        const NewEvent event =
            parseNewEvent(u"Lunch 13:00; Cafe Roma; sam@example.com, kim@example.org ;"
                          " Notes: bring the plan"_s,
                          now)
                .value_or(NewEvent{});
        QCOMPARE(event.title, u"Lunch"_s);
        QCOMPARE(event.location, u"Cafe Roma"_s);
        QCOMPARE(event.guests, (QStringList{u"sam@example.com"_s, u"kim@example.org"_s}));
        QCOMPARE(event.notes, u"bring the plan"_s);
        QVERIFY(!parseNewEvent(u"; Cafe 13:00"_s, now).has_value());
    }

    static void findsFreeTimes() {
        const auto on = [](int day, int hour, int minute = 0) {
            return QDateTime(QDate(2026, 12, day), QTime(hour, minute));
        };
        const auto busy = [](const QDateTime& start, const QDateTime& end) {
            CalendarEvent event;
            event.start = start;
            event.end = end;
            return event;
        };
        // Friday from noon, then Monday: the weekend does not count.
        const auto free =
            freeTimes({busy(on(25, 11), on(25, 13)), busy(on(25, 13, 20), on(25, 14)),
                       busy(on(28, 10), on(28, 11)), busy(on(28, 10, 30), on(28, 12))},
                      on(25, 12), 2, QTime(9, 0), QTime(18, 0));
        QStringList found;
        for (const auto& one : free) {
            found << one.start.toString(u"dd HH:mm"_s) + one.end.toString(u"-HH:mm"_s);
        }
        QCOMPARE(found,
                 QStringList({u"25 14:00-18:00"_s, u"28 09:00-10:00"_s, u"28 12:00-18:00"_s}));
    }
};

QTEST_GUILESS_MAIN(TestCalendar)
#include "test_calendar.moc"
