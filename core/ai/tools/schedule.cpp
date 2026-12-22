// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/tools/schedule.h"

#include "core/ai/tools/cron.h"

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

QDateTime nextRun(const Schedule& schedule, const QDateTime& after) {
    constexpr int kWeek = 7;
    constexpr int kDay = 24;
    if (!after.isValid()) {
        return {};
    }
    if (schedule.kind == u"once") {
        return schedule.once > after ? schedule.once : QDateTime();
    }
    if (schedule.kind == u"hourly") {
        // Counted from midnight, so that "every 6 hours" is 0, 6, 12 and 18.
        const int step = std::clamp(schedule.hours, 1, kDay);
        const int hour = ((after.time().hour() / step) + 1) * step;
        return hour < kDay ? QDateTime(after.date(), QTime(hour, 0))
                           : after.date().addDays(1).startOfDay();
    }
    if (schedule.kind == u"cron") {
        const auto cron = cronIn(schedule.cron);
        return cron ? nextCron(*cron, after) : QDateTime();
    }
    if (schedule.kind != u"daily" || !schedule.at.isValid()) {
        return {};
    }
    for (int day = 0; day <= kWeek; ++day) {
        const QDate date = after.date().addDays(day);
        const QDateTime time(date, schedule.at);
        if (time > after && (schedule.days.isEmpty() || schedule.days.contains(date.dayOfWeek()))) {
            return time;
        }
    }
    return {};
}

bool isDue(const Schedule& schedule, const QDateTime& last, const QDateTime& now) {
    const QDateTime next = nextRun(schedule, last);
    return next.isValid() && next <= now;
}

} // namespace daylayer::core
