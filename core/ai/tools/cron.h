// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QString>

#include <bitset>
#include <optional>

namespace daylayer::core {

// A time as cron writes it, "minute hour day month weekday" (AI-196): numbers, "*", lists with
// ",", ranges with "-" and steps with "/". Weekdays are 0 to 7, both ends being Sunday. When day
// and weekday are both given, either one is enough, as in cron itself. Names are not read.
struct Cron {
    std::bitset<60> minutes;
    std::bitset<24> hours;
    std::bitset<32> days;
    std::bitset<13> months;
    std::bitset<8> weekdays; // As Qt counts: 1 Monday to 7 Sunday.
    bool everyDay = false;
    bool everyWeekday = false;
};
[[nodiscard]] std::optional<Cron> cronIn(const QString& text);
// The first time after `after`; invalid when there is none, as on 30 February.
[[nodiscard]] QDateTime nextCron(const Cron& cron, const QDateTime& after);

} // namespace daylayer::core
