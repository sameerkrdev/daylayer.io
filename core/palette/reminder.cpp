// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/reminder.h"

#include <QRegularExpression>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

const QString kDuration =
    u"(?<duration>(?:\\d+(?:\\.\\d+)?\\s*(?:seconds?|secs?|s|minutes?|mins?|m|hours?|hrs?|h|days?|d)\\b\\s*(?:and\\s+)?)+)"_s;
const QString kTime =
    u"(?:(?<day>today|tomorrow)\\s+)?(?:at\\s+)(?<hour>\\d{1,2})(?::(?<minute>\\d{2}))?\\s*(?<half>am|pm)?\\b"_s;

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
    const QString day = match.captured(u"day");
    const QDateTime today(now.date(), time);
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

} // namespace daylayer::core
