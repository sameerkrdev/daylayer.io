// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/answers.h"

#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <QStringList>
#include <QTimeZone>

#include <cstdlib>
#include <optional>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr int kMaxOffset = 100000; // Days, weeks, months or years from now.

QString longDate(QDate date) {
    return QLocale::c().toString(date, u"dddd, d MMMM yyyy"_s);
}

Answer dateAnswer(QDate date, const QString& detail) {
    return {.text = longDate(date), .detail = detail, .copy = date.toString(Qt::ISODate)};
}

// Cities that name no time zone of their own, and common abbreviations.
const QHash<QString, QByteArray>& zoneNames() {
    static const QHash<QString, QByteArray> names{
        {u"utc"_s, "UTC"},
        {u"gmt"_s, "UTC"},
        {u"ist"_s, "Asia/Kolkata"},
        {u"india"_s, "Asia/Kolkata"},
        {u"delhi"_s, "Asia/Kolkata"},
        {u"new delhi"_s, "Asia/Kolkata"},
        {u"mumbai"_s, "Asia/Kolkata"},
        {u"bangalore"_s, "Asia/Kolkata"},
        {u"bengaluru"_s, "Asia/Kolkata"},
        {u"est"_s, "America/New_York"},
        {u"et"_s, "America/New_York"},
        {u"nyc"_s, "America/New_York"},
        {u"boston"_s, "America/New_York"},
        {u"washington"_s, "America/New_York"},
        {u"miami"_s, "America/New_York"},
        {u"pst"_s, "America/Los_Angeles"},
        {u"pt"_s, "America/Los_Angeles"},
        {u"sf"_s, "America/Los_Angeles"},
        {u"san francisco"_s, "America/Los_Angeles"},
        {u"seattle"_s, "America/Los_Angeles"},
        {u"la"_s, "America/Los_Angeles"},
        {u"cet"_s, "Europe/Berlin"},
        {u"germany"_s, "Europe/Berlin"},
        {u"munich"_s, "Europe/Berlin"},
        {u"france"_s, "Europe/Paris"},
        {u"spain"_s, "Europe/Madrid"},
        {u"italy"_s, "Europe/Rome"},
        {u"uk"_s, "Europe/London"},
        {u"england"_s, "Europe/London"},
        {u"japan"_s, "Asia/Tokyo"},
        {u"korea"_s, "Asia/Seoul"},
        {u"china"_s, "Asia/Shanghai"},
        {u"beijing"_s, "Asia/Shanghai"},
        {u"uae"_s, "Asia/Dubai"},
        {u"brazil"_s, "America/Sao_Paulo"},
    };
    return names;
}

std::optional<QTimeZone> zoneOf(const QString& place) {
    const QString name = place.toLower();
    if (const auto it = zoneNames().constFind(name); it != zoneNames().cend()) {
        return QTimeZone(*it);
    }
    const QByteArray city = QByteArray(name.toLatin1()).replace(' ', '_');
    const QList<QByteArray> ids = QTimeZone::availableTimeZoneIds();
    for (const QByteArray& id : ids) {
        if (id.sliced(id.lastIndexOf('/') + 1).compare(city, Qt::CaseInsensitive) == 0) {
            return QTimeZone(id);
        }
    }
    return std::nullopt;
}

Answer timeAnswer(const QDateTime& time, const QString& place, const QDateTime& now) {
    const QLocale locale = QLocale::system();
    QString detail = place;
    constexpr qsizetype kAbbreviation = 3; // "ist", "utc": written in capitals.
    if (detail.size() <= kAbbreviation) {
        detail = detail.toUpper();
    } else if (!detail.isEmpty()) {
        detail[0] = detail.at(0).toUpper();
    }
    if (time.date() != now.date()) {
        detail += u", "_s + longDate(time.date());
    }
    const QString text = locale.toString(time.time(), QLocale::ShortFormat);
    return {.text = text, .detail = detail, .copy = text};
}

// "time in tokyo", "5pm in london", "17:30 berlin to new york".
QList<Answer> zoneAnswers(const QString& query, const QDateTime& now) {
    static const QRegularExpression current(u"^(?:time|now)\\s+(?:in|at)\\s+(.+)$"_s,
                                            QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression given(
        u"^(\\d{1,2})(?::(\\d{2}))?\\s*(am|pm)?(?:\\s+(.+?))?\\s+(?:in|to)\\s+(.+)$"_s,
        QRegularExpression::CaseInsensitiveOption);
    if (const auto match = current.match(query); match.hasMatch()) {
        const auto zone = zoneOf(match.captured(1));
        return zone ? QList<Answer>{timeAnswer(now.toTimeZone(*zone), match.captured(1), now)}
                    : QList<Answer>();
    }
    const auto match = given.match(query);
    const QString half = match.captured(3).toLower();
    if (!match.hasMatch() || (half.isEmpty() && match.captured(2).isEmpty())) {
        return {};
    }
    const auto target = zoneOf(match.captured(5));
    const QString from = match.captured(4);
    const auto source = from.isEmpty() ? std::optional(now.timeZone()) : zoneOf(from);
    int hour = match.captured(1).toInt();
    if (!half.isEmpty()) {
        hour = (hour % 12) + (half == u"pm" ? 12 : 0);
    }
    const QTime clock(hour, match.captured(2).toInt());
    if (!target || !source || !clock.isValid()) {
        return {};
    }
    const QDateTime time(now.toTimeZone(*source).date(), clock, *source);
    return {timeAnswer(time.toTimeZone(*target), match.captured(5), now)};
}

std::optional<QDate> weekday(const QString& text, QDate today) {
    for (int day = 1; day <= 7; ++day) {
        if (QLocale::c().dayName(day).compare(text, Qt::CaseInsensitive) == 0 ||
            QLocale::c().dayName(day, QLocale::ShortFormat).compare(text, Qt::CaseInsensitive) ==
                0) {
            const int ahead = (day - today.dayOfWeek() + 7) % 7;
            return today.addDays(ahead == 0 ? 7 : ahead);
        }
    }
    return std::nullopt;
}

// "next" is 1, "last" -1, anything else 0.
int stepOf(const QString& word) {
    if (word == u"next") {
        return 1;
    }
    return word == u"last" ? -1 : 0;
}

// "next monday", "last friday", "monday next week", "end of month", "start of next year".
std::optional<QDate> phraseDate(const QString& name, QDate today) {
    static const QRegularExpression relative(u"^(next|last|this|coming)\\s+(\\w+)$"_s);
    static const QRegularExpression inWeek(u"^(\\w+)\\s+(next|last|this)\\s+week$"_s);
    static const QRegularExpression edge(
        u"^(start|beginning|end)\\s+of\\s+(?:the\\s+)?(?:(this|next|last)\\s+)?(week|month|year)$"_s);
    if (const auto match = relative.match(name); match.hasMatch()) {
        const auto day = weekday(match.captured(2), today); // The coming one, never today.
        if (!day || match.captured(1) != u"last") {
            return day;
        }
        return day->addDays(-7) == today ? today.addDays(-7) : day->addDays(-7);
    }
    if (const auto match = inWeek.match(name); match.hasMatch()) {
        const auto day = weekday(match.captured(1), today);
        if (!day) {
            return std::nullopt;
        }
        const QDate monday = today.addDays(1 - today.dayOfWeek() + (7 * stepOf(match.captured(2))));
        return monday.addDays(day->dayOfWeek() - 1);
    }
    const auto match = edge.match(name);
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    const int step = stepOf(match.captured(2));
    const bool end = match.captured(1) == u"end";
    const QString unit = match.captured(3);
    if (unit == u"week") {
        const QDate monday = today.addDays(1 - today.dayOfWeek() + (7 * step));
        return end ? monday.addDays(6) : monday;
    }
    if (unit == u"month") {
        const QDate first = QDate(today.year(), today.month(), 1).addMonths(step);
        return end ? first.addDays(first.daysInMonth() - 1) : first;
    }
    const int year = today.year() + step;
    return end ? QDate(year, 12, 31) : QDate(year, 1, 1);
}

// A day said in words: "today", "friday", "next friday", "end of month".
std::optional<QDate> namedDate(const QString& name, QDate today, bool past) {
    if (name == u"today") {
        return today;
    }
    if (name == u"tomorrow" || name == u"yesterday") {
        return today.addDays(name == u"tomorrow" ? 1 : -1);
    }
    if (const auto day = weekday(name, today)) {
        return past ? day->addDays(-7) : *day;
    }
    return phraseDate(name, today);
}

// `past` picks last year's date rather than next year's when the year is left out.
std::optional<QDate> dateOf(const QString& text, QDate today, bool past) {
    const QString name = text.toLower();
    if (const auto day = namedDate(name, today, past)) {
        return day;
    }
    const QString plain = name == u"christmas" ? u"25 dec"_s : QString(name).remove(u',');
    for (const QString& format :
         {u"yyyy-M-d"_s, u"d MMM yyyy"_s, u"d MMMM yyyy"_s, u"MMM d yyyy"_s, u"MMMM d yyyy"_s}) {
        if (const QDate date = QLocale::c().toDate(plain, format); date.isValid()) {
            return date;
        }
    }
    for (const QString& format :
         {u"d MMM yyyy"_s, u"d MMMM yyyy"_s, u"MMM d yyyy"_s, u"MMMM d yyyy"_s}) {
        const QString year = u' ' + QString::number(today.year());
        QDate date = QLocale::c().toDate(plain + year, format);
        if (date.isValid()) {
            if (past ? date > today : date < today) {
                date = date.addYears(past ? -1 : 1);
            }
            return date;
        }
    }
    return std::nullopt;
}

QDate moved(QDate date, int amount, const QString& unit) {
    if (unit.startsWith(u"day")) {
        return date.addDays(amount);
    }
    if (unit.startsWith(u"week")) {
        return date.addDays(qint64{7} * amount);
    }
    return unit.startsWith(u"month") ? date.addMonths(amount) : date.addYears(amount);
}

// "today + 30 days", "in 2 weeks", "3 months ago", "10 days from now", "friday - 1 week".
QList<Answer> offsetAnswers(const QString& query, QDate today) {
    static const QString amount = u"(\\d{1,6})\\s+(days?|weeks?|months?|years?)"_s;
    static const auto options = QRegularExpression::CaseInsensitiveOption;
    static const QRegularExpression ahead(
        u"^(?:in\\s+"_s + amount + u"|"_s + amount + u"\\s+from\\s+(?:now|today))$"_s, options);
    static const QRegularExpression ago(u"^"_s + amount + u"\\s+ago$"_s, options);
    static const QRegularExpression sum(u"^(.+?)\\s*([+-])\\s*"_s + amount + u"$"_s, options);
    QDate start = today;
    int count = 0;
    QString unit;
    if (const auto match = ahead.match(query); match.hasMatch()) {
        const int group = match.captured(1).isEmpty() ? 3 : 1;
        count = match.captured(group).toInt();
        unit = match.captured(group + 1);
    } else if (const auto past = ago.match(query); past.hasMatch()) {
        count = -past.captured(1).toInt();
        unit = past.captured(2);
    } else if (const auto both = sum.match(query); both.hasMatch()) {
        const auto date = dateOf(both.captured(1), today, false);
        if (!date) {
            return {};
        }
        start = *date;
        count = both.captured(3).toInt() * (both.captured(2) == u"-" ? -1 : 1);
        unit = both.captured(4);
    } else {
        return {};
    }
    const QDate date = moved(start, count, unit.toLower());
    if (std::abs(count) > kMaxOffset || !date.isValid()) {
        return {};
    }
    return {dateAnswer(date, query)};
}

QString dayCount(qint64 days) {
    return std::abs(days) == 1 ? u"%1 day"_s.arg(days) : u"%1 days"_s.arg(days);
}

// "2027-03-01 - 2026-12-21", "days between 1 jan and 1 mar": the days from one to the other.
QList<Answer> betweenAnswers(const QString& query, QDate today) {
    static const QRegularExpression minus(u"^(.+?)\\s+-\\s+(.+)$"_s);
    static const QRegularExpression between(u"^(?:days\\s+)?between\\s+(.+?)\\s+and\\s+(.+)$"_s,
                                            QRegularExpression::CaseInsensitiveOption);
    QDate from;
    QDate to;
    if (const auto match = minus.match(query); match.hasMatch()) {
        const auto later = dateOf(match.captured(1), today, false);
        const auto earlier = dateOf(match.captured(2), today, false);
        if (!later || !earlier) {
            return {};
        }
        from = *earlier;
        to = *later;
    } else if (const auto range = between.match(query); range.hasMatch()) {
        const auto first = dateOf(range.captured(1), today, false);
        const auto second = dateOf(range.captured(2), today, false);
        if (!first || !second) {
            return {};
        }
        from = *first;
        to = *second;
    } else {
        return {};
    }
    const qint64 days = from.daysTo(to);
    const QString format = u"d MMM yyyy"_s;
    return {{.text = dayCount(days),
             .detail = QLocale::c().toString(from, format) + u" to "_s +
                       QLocale::c().toString(to, format),
             .copy = QString::number(days)}};
}

// "days in february", "days in february 2028".
QList<Answer> monthLength(const QString& name, QDate today) {
    static const QRegularExpression pattern(u"^days\\s+in\\s+([a-z]+)(?:\\s+(\\d{4}))?$"_s);
    const auto match = pattern.match(name);
    if (!match.hasMatch()) {
        return {};
    }
    for (int month = 1; month <= 12; ++month) {
        if (QLocale::c().monthName(month).compare(match.captured(1), Qt::CaseInsensitive) == 0 ||
            QLocale::c()
                    .monthName(month, QLocale::ShortFormat)
                    .compare(match.captured(1), Qt::CaseInsensitive) == 0) {
            const int year = match.captured(2).isEmpty() ? today.year() : match.captured(2).toInt();
            const int days = QDate(year, month, 1).daysInMonth();
            return {{.text = dayCount(days),
                     .detail = QLocale::c().monthName(month) + u' ' + QString::number(year),
                     .copy = QString::number(days)}};
        }
    }
    return {};
}

} // namespace

QList<Answer> dateAnswers(const QString& query, const QDateTime& now) {
    static const QRegularExpression distance(u"^(?:days?\\s+)?(until|till|since)\\s+(.+)$"_s,
                                             QRegularExpression::CaseInsensitiveOption);
    const QDate today = now.date();
    if (const auto match = distance.match(query); match.hasMatch()) {
        const bool past = match.captured(1).compare(u"since", Qt::CaseInsensitive) == 0;
        const auto date = dateOf(match.captured(2), today, past);
        if (!date) {
            return {};
        }
        const qint64 days = past ? date->daysTo(today) : today.daysTo(*date);
        return {{.text = days == 1 ? u"1 day"_s : u"%1 days"_s.arg(days),
                 .detail = longDate(*date),
                 .copy = QString::number(days)}};
    }
    if (QList<Answer> between = betweenAnswers(query, today); !between.isEmpty()) {
        return between;
    }
    const QString name = query.toLower();
    if (const auto date = phraseDate(name, today)) {
        return {dateAnswer(*date, query)};
    }
    if (QList<Answer> days = monthLength(name, today); !days.isEmpty()) {
        return days;
    }
    if (name == u"week number" || name == u"week") {
        const QString week = QString::number(today.weekNumber());
        return {{.text = u"Week "_s + week, .detail = longDate(today), .copy = week}};
    }
    if (name == u"today" || name == u"tomorrow" || name == u"yesterday" || name == u"date") {
        const auto date = dateOf(name == u"date" ? u"today"_s : name, today, false);
        return {dateAnswer(date.value_or(today), query)};
    }
    if (QList<Answer> offset = offsetAnswers(query, today); !offset.isEmpty()) {
        return offset;
    }
    return zoneAnswers(query, now);
}

} // namespace daylayer::core
