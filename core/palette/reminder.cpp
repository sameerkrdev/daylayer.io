// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/reminder.h"

#include <QRegularExpression>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

const QString kDuration =
    u"(?<duration>(?:\\d+(?:\\.\\d+)?\\s*(?:seconds?|secs?|s|minutes?|mins?|m|hours?|hrs?|h|days?|d)\\b\\s*(?:and\\s+)?)+)"_s;
const QString kTime =
    u"(?:(?:on\\s+)?(?<day>today|tomorrow|monday|tuesday|wednesday|thursday|friday|saturday|sunday)\\s+)?(?:at\\s+)(?<hour>\\d{1,2})(?::(?<minute>\\d{2}))?\\s*(?<half>am|pm)?\\b"_s;

const QStringList& weekdays() {
    static const QStringList days{u"monday"_s, u"tuesday"_s,  u"wednesday"_s, u"thursday"_s,
                                  u"friday"_s, u"saturday"_s, u"sunday"_s};
    return days;
}

qint64 secondsIn(const QString& duration) {
    static const QRegularExpression part(u"(\\d+(?:\\.\\d+)?)\\s*([smhd])"_s);
    double seconds = 0;
    for (auto it = part.globalMatch(duration); it.hasNext();) {
        const auto match = it.next();
        const double amount = match.captured(1).toDouble();
        switch (match.captured(2).at(0).unicode()) {
        case u'd':
            seconds += amount * 24 * 60 * 60;
            break;
        case u'h':
            seconds += amount * 60 * 60;
            break;
        case u'm':
            seconds += amount * 60;
            break;
        default:
            seconds += amount;
        }
    }
    return qRound64(seconds);
}

// The next time the clock shows what `match` caught. Invalid for 25:00 and the like.
QDateTime nextTime(const QRegularExpressionMatch& match, const QDateTime& now) {
    int hour = match.captured(u"hour").toInt();
    const QString half = match.captured(u"half");
    if (!half.isEmpty()) {
        if (hour < 1 || hour > 12) {
            return {};
        }
        hour = (hour % 12) + (half == u"pm" ? 12 : 0);
    }
    const QTime time(hour, match.captured(u"minute").toInt());
    if (!time.isValid()) {
        return {};
    }
    const QString day = match.captured(u"day").toLower();
    const QDateTime today(now.date(), time);
    if (const auto weekday = weekdays().indexOf(day); weekday >= 0) {
        const auto days = (weekday + 1 - now.date().dayOfWeek() + 7) % 7;
        return days == 0 && today <= now ? today.addDays(7) : today.addDays(days);
    }
    if (day == u"tomorrow" || (day.isEmpty() && today <= now)) {
        return {now.date().addDays(1), time};
    }
    return today > now ? today : QDateTime();
}

// "to call mum" -> "call mum".
QString cleaned(const QString& text) {
    static const QRegularExpression lead(u"^(?:to|about|for|that)\\s+"_s,
                                         QRegularExpression::CaseInsensitiveOption);
    return text.trimmed().remove(lead);
}

} // namespace

std::optional<Reminder> parseReminder(const QString& query, const QDateTime& now) {
    constexpr qint64 kMaxSeconds = qint64{366} * 24 * 60 * 60;
    static const QList<QRegularExpression> patterns = [] {
        QList<QRegularExpression> list;
        const QStringList texts{
            u"^(?:timer|countdown)\\s+(?:for\\s+|of\\s+)?"_s + kDuration + u"(?<text>.*)$"_s,
            u"^(?:timer|countdown)\\s+(?<minutes>\\d{1,4})$"_s,
            u"^remind(?:\\s+me)?\\s+(?:in|after)\\s+"_s + kDuration + u"(?<text>.*)$"_s,
            u"^remind(?:\\s+me)?\\s+(?<text>.+)\\s+(?:in|after)\\s+"_s + kDuration + u"$"_s,
            u"^remind(?:\\s+me)?\\s+"_s + kTime + u"(?<text>.*)$"_s,
            u"^remind(?:\\s+me)?\\s+(?<text>.+?)\\s+"_s + kTime + u"$"_s,
            QString(u"^alarm\\s+"_s + kTime + u"(?<text>.*)$"_s)
                .replace(u"(?:at\\s+)"_s, u"(?:at\\s+)?"_s)};
        for (const QString& text : texts) {
            list.append(QRegularExpression(text, QRegularExpression::CaseInsensitiveOption));
        }
        return list;
    }();
    const QString text = query.simplified();
    for (const QRegularExpression& pattern : patterns) {
        const auto match = pattern.match(text);
        if (!match.hasMatch()) {
            continue;
        }
        Reminder reminder{.at = {}, .text = cleaned(match.captured(u"text"))};
        if (match.hasCaptured(u"hour")) {
            reminder.at = nextTime(match, now);
        } else {
            const qint64 seconds = match.hasCaptured(u"minutes")
                                       ? match.captured(u"minutes").toLongLong() * 60
                                       : secondsIn(match.captured(u"duration").toLower());
            if (seconds > 0 && seconds <= kMaxSeconds) {
                reminder.at = now.addSecs(seconds);
            }
        }
        if (reminder.at.isValid()) {
            return reminder;
        }
    }
    return std::nullopt;
}

QString timeIn(const QString& text, const QDateTime& now) {
    static const QStringList hours{u"one"_s,  u"two"_s, u"three"_s,  u"four"_s,
                                   u"five"_s, u"six"_s, u"seven"_s,  u"eight"_s,
                                   u"nine"_s, u"ten"_s, u"eleven"_s, u"twelve"_s};
    static const QRegularExpression time(
        u"\\b(?:(today|tomorrow|%1)\\s+)?at\\s+(?:(\\d{1,2})(:\\d{2})?\\s*(am|pm)?|(%2))\\b"_s.arg(
            weekdays().join(u'|'), hours.join(u'|')),
        QRegularExpression::CaseInsensitiveOption);
    for (auto it = time.globalMatch(text); it.hasNext();) {
        const auto match = it.next();
        QString day = match.captured(1).toLower();
        const QString minute = match.captured(3);
        const QString half = match.captured(4).toLower();
        if (day.isEmpty() && minute.isEmpty() && half.isEmpty()) {
            continue; // "at 5" may be anything.
        }
        const auto word = hours.indexOf(match.captured(5).toLower());
        const QString hour = word >= 0 ? QString::number(word + 1) : match.captured(2);
        const QString clock =
            hour + (minute.isEmpty() && half.isEmpty() ? u":00"_s : minute) + half;
        if (!parseReminder(u"remind me %1 at %2 to x"_s.arg(day, clock), now)) {
            continue;
        }
        if (!day.isEmpty()) {
            day[0] = day.at(0).toUpper();
        }
        return u"%1 at %2"_s.arg(day, clock).trimmed();
    }
    return {};
}

} // namespace daylayer::core
