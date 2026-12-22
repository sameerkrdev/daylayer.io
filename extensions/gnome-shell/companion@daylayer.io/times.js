// SPDX-License-Identifier: GPL-3.0-or-later
// Times for the clock, calendar, countdown and timer widgets. It knows nothing of the shell, so
// that Node can check it.

const DAY = 24 * 60 * 60 * 1000;

// The hands of a clock in degrees from the top.
export function hands(hour, minute, second) {
    return {hour: (hour % 12) * 30 + minute / 2, minute: minute * 6 + second / 10, second: second * 6};
}

// Milliseconds until the next second or minute begins; never 0, so that no timer runs twice.
export function untilNext(now, seconds) {
    const step = seconds ? 1000 : 60000;
    return step - now % step + 5;
}

// Six weeks around a month, 0 for January, as [{day, month, year, other}]; weeks start on day
// `first`, 0 for Sunday.
export function monthDays(year, month, first) {
    const before = (new Date(year, month, 1).getDay() - first + 7) % 7;
    return Array.from({length: 42}, (_unused, index) => {
        const date = new Date(year, month, 1 - before + index);
        return {
            day: date.getDate(), month: date.getMonth(), year: date.getFullYear(),
            other: date.getMonth() !== ((month % 12) + 12) % 12,
        };
    });
}

// Whole days from today to a date written as "2027-01-31", by the calendar and not by hours, so
// that summer time does not count. Null for no date.
export function daysUntil(date, now) {
    const found = /^(\d{4})-(\d\d)-(\d\d)$/.exec(date ?? '');
    if (!found)
        return null;
    const [year, month, day] = found.slice(1).map(Number);
    const at = new Date(Date.UTC(year, month - 1, day));
    if (at.getUTCMonth() !== month - 1 || at.getUTCDate() !== day)
        return null;
    return Math.round((at - Date.UTC(now.getFullYear(), now.getMonth(), now.getDate())) / DAY);
}

// What a timer or stopwatch shows now, in milliseconds. `state` is {mode, length, started, passed}:
// `started` is when it was last started, 0 while it stands, and `passed` what had run before.
export function shownTime({mode, length = 0, started = 0, passed = 0}, now) {
    const run = passed + (started > 0 ? Math.max(0, now - started) : 0);
    return mode === 'stopwatch' ? run : Math.max(0, length - run);
}

// "4:05", "1:02:09". A timer shows 0:01 until it is over, so it rounds up.
export function clockText(milliseconds, up) {
    const all = up ? Math.ceil(milliseconds / 1000) : Math.floor(milliseconds / 1000);
    const two = value => String(value).padStart(2, '0');
    const hours = Math.floor(all / 3600);
    const minutes = Math.floor(all / 60) % 60;
    return hours > 0 ? `${hours}:${two(minutes)}:${two(all % 60)}` : `${minutes}:${two(all % 60)}`;
}
