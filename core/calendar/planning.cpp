// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/calendar/planning.h"

#include "core/answers/answers.h"

#include <QRegularExpression>
#include <QStringList>
#include <QTimeZone>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr int kDaysInWeek = 7;

// Takes what `pattern` finds out of the text.
QRegularExpressionMatch take(QString& text, const QString& pattern) {
    const auto match =
        QRegularExpression(pattern, QRegularExpression::CaseInsensitiveOption).match(text);
    if (match.hasMatch()) {
        text.replace(match.capturedStart(), match.capturedLength(), u" "_s);
    }
    return match;
}

// "3", "30" and "pm" as a time. Invalid for 25:00 and 13 pm.
QTime clock(const QString& hourText, const QString& minute, const QString& half) {
    int hour = hourText.toInt();
    if (!half.isEmpty()) {
        if (hour < 1 || hour > 12) {
            return {};
        }
        hour = (hour % 12) + (half.compare(u"pm", Qt::CaseInsensitive) == 0 ? 12 : 0);
    }
    return {hour, minute.toInt()};
}

// The day a text names, taken out of it: "tomorrow", "friday", "25 dec", "2026-12-25".
QDate takeDay(QString& text, QDate today) {
    static const QStringList months{u"jan"_s, u"feb"_s, u"mar"_s, u"apr"_s, u"may"_s, u"jun"_s,
                                    u"jul"_s, u"aug"_s, u"sep"_s, u"oct"_s, u"nov"_s, u"dec"_s};
    static const QStringList days{u"mon"_s, u"tue"_s, u"wed"_s, u"thu"_s,
                                  u"fri"_s, u"sat"_s, u"sun"_s};
    if (const auto iso = take(text, u"\\b(?:on\\s+)?(\\d{4}-\\d{2}-\\d{2})\\b"_s); iso.hasMatch()) {
        return QDate::fromString(iso.captured(1), Qt::ISODate);
    }
    const auto dated = take(text, u"\\b(?:on\\s+)?(\\d{1,2})(?:st|nd|rd|th)?\\s+("_s +
                                      months.join(u'|') + u")[a-z]*\\b(?:\\s+(\\d{4})\\b)?"_s);
    if (dated.hasMatch()) {
        const auto month = static_cast<int>(months.indexOf(dated.captured(2).toLower())) + 1;
        const QDate day(dated.hasCaptured(3) ? dated.captured(3).toInt() : today.year(), month,
                        dated.captured(1).toInt());
        return day < today && !dated.hasCaptured(3) ? day.addYears(1) : day;
    }
    if (const auto near = take(text, u"\\b(today|tomorrow)\\b"_s); near.hasMatch()) {
        return near.captured(1).compare(u"today", Qt::CaseInsensitive) == 0 ? today
                                                                            : today.addDays(1);
    }
    const auto named =
        take(text, u"\\b(?:on\\s+|next\\s+)?(mon|tues?|wed(?:nes)?|thu(?:rs)?|fri|sat(?:ur)?|sun)"
                   "day\\b"_s);
    if (named.hasMatch()) {
        const auto weekday = static_cast<int>(days.indexOf(named.captured(1).first(3).toLower()));
        const int ahead = (weekday + 1 - today.dayOfWeek() + kDaysInWeek) % kDaysInWeek;
        return today.addDays(ahead == 0 ? kDaysInWeek : ahead);
    }
    return {};
}

QString escaped(QString text) {
    return text.replace(u'\\', u"\\\\"_s)
        .replace(u';', u"\\;"_s)
        .replace(u',', u"\\,"_s)
        .replace(u'\n', u"\\n"_s);
}

// What and when, without the parts after semicolons.
std::optional<NewEvent> parseWhen(const QString& text, const QDateTime& now) {
    QString rest = text.simplified();
    constexpr qint64 kMinute = 60;
    constexpr qint64 kHour = 3600;
    qint64 length = kHour;
    if (const auto lasts =
            take(rest, u"\\bfor\\s+(\\d{1,3}(?:\\.\\d)?)\\s*(minutes?|mins?|m|hours?|hrs?|h)$"_s);
        lasts.hasMatch()) {
        const bool hours = lasts.captured(2).startsWith(u'h', Qt::CaseInsensitive);
        length =
            qRound64(lasts.captured(1).toDouble() * static_cast<double>(hours ? kHour : kMinute));
    }
    const QDate day = takeDay(rest, now.date());
    // A bare number is no time: it needs "at", minutes, or am or pm.
    const QString time = u"(\\d{1,2})(?::(\\d{2}))?\\s*(am|pm)?\\b"_s;
    const auto when =
        take(rest, u"(?:\\bat\\s+(?=\\d)|\\b(?=\\d{1,2}:\\d{2}|\\d{1,2}\\s*[ap]m\\b))"_s + time +
                       u"(?:\\s*(?:-|–|to|until)\\s*"_s + time + u")?"_s);
    NewEvent event{.title = rest.simplified(), .start = {}, .end = {}, .allDay = !when.hasMatch()};
    if (event.title.isEmpty() || (event.allDay && !day.isValid()) || length <= 0) {
        return std::nullopt;
    }
    if (event.allDay) {
        event.start = QDateTime(day, QTime(0, 0));
        event.end = event.start.addDays(1);
        return event;
    }
    const QTime from = clock(when.captured(1), when.captured(2), when.captured(3));
    if (!from.isValid()) {
        return std::nullopt;
    }
    event.start = QDateTime(day.isValid() ? day : now.date(), from);
    if (!day.isValid() && event.start <= now) {
        event.start = event.start.addDays(1);
    }
    event.end = event.start.addSecs(length);
    if (when.hasCaptured(4)) {
        const QTime to = clock(when.captured(4), when.captured(5), when.captured(6));
        if (!to.isValid()) {
            return std::nullopt;
        }
        event.end = QDateTime(event.start.date(), to);
        if (event.end <= event.start) {
            event.end = event.end.addDays(1);
        }
    }
    return event;
}

} // namespace

std::optional<NewEvent> eventBetween(const QString& start, const QString& end,
                                     const QDateTime& now) {
    // Read as an event with a title of one letter, which must be all that is left.
    const auto read = [](const QString& text, const QDateTime& from) {
        std::optional<NewEvent> found = parseWhen(u"x "_s + text, from);
        return found && found->title == u"x" ? found : std::nullopt;
    };
    std::optional<NewEvent> event = read(start, now);
    if (!event || end.trimmed().isEmpty()) {
        return event;
    }
    const std::optional<NewEvent> until = read(end, event->start);
    if (!until || until->allDay != event->allDay) {
        return std::nullopt;
    }
    event->end = event->allDay ? until->end : until->start;
    return event->end > event->start ? event : std::nullopt;
}

std::optional<NewEvent> parseNewEvent(const QString& text, const QDateTime& now) {
    static const QRegularExpression address(
        u"^[^\\s@,;:<>\"]+@[^\\s@,;:<>\"]+\\.[^\\s@,;:<>\"]+$"_s);
    static const QRegularExpression notes(u"^notes?:\\s*"_s,
                                          QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression gaps(u"[\\s,]+"_s);
    QStringList parts = text.split(u';');
    std::optional<NewEvent> event = parseWhen(parts.takeFirst(), now);
    if (!event) {
        return std::nullopt;
    }
    for (const QString& part : std::as_const(parts)) {
        const QString detail = part.simplified();
        const QStringList words = detail.split(gaps, Qt::SkipEmptyParts);
        if (words.isEmpty()) {
            continue;
        }
        if (std::ranges::all_of(
                words, [](const QString& word) { return address.match(word).hasMatch(); })) {
            event->guests << words;
        } else if (const auto match = notes.match(detail); match.hasMatch()) {
            event->notes = detail.sliced(match.capturedLength());
        } else {
            event->location = detail;
        }
    }
    return event;
}

QString eventText(const NewEvent& event, const QString& uid, const QDateTime& now) {
    const auto utc = [](const QDateTime& time) {
        return time.toUTC().toString(u"yyyyMMdd'T'HHmmss'Z'"_s);
    };
    const auto when = [&event, &utc](const QString& name, const QDateTime& time) {
        return event.allDay ? name + u";VALUE=DATE:"_s + time.date().toString(u"yyyyMMdd"_s)
                            : name + u':' + utc(time);
    };
    QStringList lines{u"BEGIN:VEVENT"_s,           u"UID:"_s + uid,
                      u"DTSTAMP:"_s + utc(now),    when(u"DTSTART"_s, event.start),
                      when(u"DTEND"_s, event.end), u"SUMMARY:"_s + escaped(event.title)};
    if (!event.location.isEmpty()) {
        lines << u"LOCATION:"_s + escaped(event.location);
    }
    if (!event.notes.isEmpty()) {
        lines << u"DESCRIPTION:"_s + escaped(event.notes);
    }
    // shortcut: without an ORGANIZER, as the user's own address is not known here; add it when a
    // calendar server refuses guests for that.
    for (const QString& guest : event.guests) {
        lines << u"ATTENDEE;PARTSTAT=NEEDS-ACTION;RSVP=TRUE:mailto:"_s + guest;
    }
    lines << u"END:VEVENT"_s;
    return lines.join(u"\r\n"_s) + u"\r\n"_s;
}

QList<FreeTime> freeTimes(const QList<CalendarEvent>& events, const QDateTime& now, int days,
                          QTime opens, QTime closes) {
    constexpr qint64 kShortest = 1800;
    QList<FreeTime> result;
    QDate day = now.date();
    for (int counted = 0; counted < days; day = day.addDays(1)) {
        if (day.dayOfWeek() > Qt::Friday) {
            continue;
        }
        ++counted;
        const QDateTime end(day, closes);
        QDateTime free = std::max(QDateTime(day, opens), now);
        const auto add = [&result, &free](const QDateTime& until) {
            if (free.secsTo(until) >= kShortest) {
                result.append({.start = free, .end = until});
            }
        };
        for (const CalendarEvent& event : events) { // In order of their start.
            if (event.allDay || event.end <= free || event.start >= end) {
                continue;
            }
            add(event.start);
            free = std::max(free, event.end.toLocalTime());
        }
        add(end);
    }
    return result;
}

QString meetingWords(const QString& title, const QDateTime& start, const QDateTime& now) {
    constexpr qsizetype kLongest = 32;
    constexpr qint64 kMinute = 60;
    QString name = title;
    name.remove(QRegularExpression(u"\\p{Cf}"_s)); // Such as those that turn the direction round.
    name = name.simplified();
    if (name.size() > kLongest) {
        name = name.first(kLongest - 1).trimmed() + u'…';
    }
    const qint64 left = now.secsTo(start);
    if (left <= 0) {
        return u"%1 now"_s.arg(name);
    }
    const qint64 minutes = (left + kMinute - 1) / kMinute; // As in the palette.
    return u"%1 in %2"_s.arg(name, timeSpan(static_cast<double>(minutes * kMinute)));
}

} // namespace daylayer::core
