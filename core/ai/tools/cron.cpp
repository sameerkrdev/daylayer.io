// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/tools/cron.h"

#include <QStringList>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

// Digits only: toInt() would take "+5" and " 5" too.
std::optional<int> numberIn(QStringView text) {
    int value = 0;
    if (text.isEmpty() || text.size() > 2) {
        return std::nullopt;
    }
    for (const QChar digit : text) {
        if (digit < u'0' || digit > u'9') {
            return std::nullopt;
        }
        value = (value * 10) + (digit.unicode() - u'0');
    }
    return value;
}

// One part of a list: "*", "5", "1-5", and each of them with "/2".
template <typename Bits> bool addPart(QStringView part, int lowest, int highest, Bits& bits) {
    const qsizetype slash = part.indexOf(u'/');
    const std::optional<int> step = slash < 0 ? 1 : numberIn(part.sliced(slash + 1));
    const QStringView range = slash < 0 ? part : part.first(slash);
    std::optional<int> first = lowest;
    std::optional<int> last = highest;
    if (range != u"*") {
        const qsizetype dash = range.indexOf(u'-');
        first = numberIn(dash < 0 ? range : range.first(dash));
        if (dash >= 0) {
            last = numberIn(range.sliced(dash + 1));
        } else if (slash < 0) {
            last = first; // "5/10" goes on to the end, as in most crons.
        }
    }
    if (!step || *step == 0 || !first || !last || *first < lowest || *last > highest ||
        *first > *last) {
        return false;
    }
    for (int value = *first; value <= *last; value += *step) {
        bits.set(static_cast<std::size_t>(value));
    }
    return true;
}

template <typename Bits> bool read(const QString& field, int lowest, int highest, Bits& bits) {
    const QStringList parts = field.split(u',');
    for (const QString& part : parts) {
        if (!addPart(QStringView(part), lowest, highest, bits)) {
            return false;
        }
    }
    return true;
}

bool isDay(const Cron& cron, const QDate& date) {
    const bool day = cron.days.test(static_cast<std::size_t>(date.day()));
    const bool weekday = cron.weekdays.test(static_cast<std::size_t>(date.dayOfWeek()));
    if (!cron.months.test(static_cast<std::size_t>(date.month()))) {
        return false;
    }
    return cron.everyDay || cron.everyWeekday ? day && weekday : day || weekday;
}

} // namespace

std::optional<Cron> cronIn(const QString& text) {
    const QStringList fields = text.simplified().split(u' ');
    if (fields.size() != 5) {
        return std::nullopt;
    }
    Cron cron;
    if (!read(fields.at(0), 0, 59, cron.minutes) || !read(fields.at(1), 0, 23, cron.hours) ||
        !read(fields.at(2), 1, 31, cron.days) || !read(fields.at(3), 1, 12, cron.months) ||
        !read(fields.at(4), 0, 7, cron.weekdays)) {
        return std::nullopt;
    }
    if (cron.weekdays.test(0)) {
        cron.weekdays.set(7);
    }
    cron.everyDay = fields.at(2).startsWith(u'*');
    cron.everyWeekday = fields.at(4).startsWith(u'*');
    return cron;
}

QDateTime nextCron(const Cron& cron, const QDateTime& after) {
    constexpr int kFarthest = 8 * 366; // From one 29 February to the next, over the year 2100.
    if (!after.isValid()) {
        return {};
    }
    for (int offset = 0; offset <= kFarthest; ++offset) {
        const QDate date = after.date().addDays(offset);
        if (!isDay(cron, date)) {
            continue;
        }
        for (std::size_t hour = 0; hour < cron.hours.size(); ++hour) {
            for (std::size_t minute = 0; cron.hours.test(hour) && minute < cron.minutes.size();
                 ++minute) {
                if (!cron.minutes.test(minute)) {
                    continue;
                }
                // In the hour that summer time leaves out, Qt gives the same minute an hour later.
                const QDateTime time(date, QTime(static_cast<int>(hour), static_cast<int>(minute)));
                if (time > after) {
                    return time;
                }
            }
        }
    }
    return {};
}

} // namespace daylayer::core
