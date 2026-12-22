// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/calendar/ical.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QTimeZone>
#include <QUrl>

#include <algorithm>
#include <optional>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr int kDaysInWeek = 7;
constexpr int kMostDates = 20000; // A guard against rules that never end in the range.

struct Property {
    QString name; // In capitals.
    QHash<QString, QString> params;
    QString value;
};

struct Component {
    QList<Property> properties;

    [[nodiscard]] const Property* find(const QString& name) const {
        const auto found = std::ranges::find(properties, name, &Property::name);
        return found == properties.end() ? nullptr : &*found;
    }
    [[nodiscard]] QString text(const QString& name) const;
};

QString unescaped(const QString& text) {
    QString result;
    result.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text.at(i) == u'\\' && i + 1 < text.size()) {
            const QChar next = text.at(++i);
            result.append(next == u'n' || next == u'N' ? QChar(u'\n') : next);
        } else {
            result.append(text.at(i));
        }
    }
    return result;
}

QString Component::text(const QString& name) const {
    const Property* property = find(name);
    return property == nullptr ? QString() : unescaped(property->value);
}

Property parseLine(const QString& line) {
    bool quoted = false;
    qsizetype colon = -1;
    for (qsizetype i = 0; i < line.size() && colon < 0; ++i) {
        if (line.at(i) == u'"') {
            quoted = !quoted;
        } else if (line.at(i) == u':' && !quoted) {
            colon = i;
        }
    }
    if (colon < 0) {
        return {};
    }
    const QStringList head = line.left(colon).split(u';');
    Property property{
        .name = head.constFirst().trimmed().toUpper(), .params = {}, .value = line.mid(colon + 1)};
    for (const QString& param : head.mid(1)) {
        const qsizetype equals = param.indexOf(u'=');
        if (equals > 0) {
            property.params.insert(param.left(equals).toUpper(),
                                   param.mid(equals + 1).remove(u'"'));
        }
    }
    return property;
}

// The VEVENTs, without what they hold (alarms). Folded lines are joined first.
QList<Component> eventsOf(QString ics) {
    ics.replace(u"\r\n"_s, u"\n"_s).replace(u"\n "_s, QString()).replace(u"\n\t"_s, QString());
    QList<Component> result;
    Component current;
    bool inEvent = false;
    int depth = 0;
    for (const QString& line : ics.split(u'\n', Qt::SkipEmptyParts)) {
        const Property property = parseLine(line);
        const QString value = property.value.trimmed().toUpper();
        if (property.name == u"BEGIN") {
            if (inEvent) {
                ++depth;
            } else if (value == u"VEVENT") {
                inEvent = true;
                current = {};
            }
        } else if (property.name == u"END" && inEvent) {
            if (depth > 0) {
                --depth;
            } else {
                inEvent = false;
                result.append(current);
            }
        } else if (inEvent && depth == 0 && !property.name.isEmpty()) {
            current.properties.append(property);
        }
    }
    return result;
}

// A TZID as a zone: an IANA name, a Windows name, or Evolution's own
// "/freeassociation.sourceforge.net/Asia/Kolkata". Local time when there is none.
QTimeZone zoneOf(const QString& id) {
    // An empty name would be taken as the computer's own zone.
    const auto named = [](const QByteArray& name) {
        return name.isEmpty() ? QTimeZone() : QTimeZone(name);
    };
    QTimeZone zone = named(id.toUtf8());
    if (!zone.isValid()) {
        zone = named(QTimeZone::windowsIdToDefaultIanaId(id.toUtf8()));
    }
    for (QString rest = id; !zone.isValid() && rest.contains(u'/');) {
        rest = rest.section(u'/', 1);
        zone = named(rest.toUtf8());
    }
    return zone.isValid() ? zone : QTimeZone(QTimeZone::LocalTime);
}

struct When {
    QDateTime time;
    bool date = false; // A whole day, with no time.
};

std::optional<When> whenOf(const QString& value, const QString& zone, bool date) {
    const QString text = value.trimmed();
    constexpr qsizetype kDateLength = 8;
    if (date || text.size() == kDateLength) {
        const QDate day = QDate::fromString(text, u"yyyyMMdd"_s);
        return day.isValid()
                   ? std::optional(When{.time = QDateTime(day, QTime(0, 0)), .date = true})
                   : std::nullopt;
    }
    constexpr qsizetype kTimeLength = 15;
    const QDateTime plain = QDateTime::fromString(text.left(kTimeLength), u"yyyyMMdd'T'HHmmss"_s);
    if (!plain.isValid()) {
        return std::nullopt;
    }
    const QTimeZone where = text.endsWith(u'Z') ? QTimeZone(QTimeZone::UTC) : zoneOf(zone);
    return When{.time = QDateTime(plain.date(), plain.time(), where), .date = false};
}

std::optional<When> whenOf(const Property* property) {
    if (property == nullptr) {
        return std::nullopt;
    }
    return whenOf(property->value, property->params.value(u"TZID"_s),
                  property->params.value(u"VALUE"_s).compare(u"DATE", Qt::CaseInsensitive) == 0);
}

// "PT1H30M", "P1D", "P2W" in seconds.
std::optional<qint64> secondsOf(const QString& duration) {
    static const QRegularExpression pattern(
        u"^([+-])?P(?:(\\d+)W)?(?:(\\d+)D)?(?:T(?:(\\d+)H)?(?:(\\d+)M)?(?:(\\d+)S)?)?$"_s);
    const auto match = pattern.match(duration.trimmed().toUpper());
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    constexpr qint64 kWeek = 604800;
    constexpr qint64 kDay = 86400;
    constexpr qint64 kHour = 3600;
    constexpr qint64 kMinute = 60;
    const qint64 seconds =
        (match.captured(2).toLongLong() * kWeek) + (match.captured(3).toLongLong() * kDay) +
        (match.captured(4).toLongLong() * kHour) + (match.captured(5).toLongLong() * kMinute) +
        match.captured(6).toLongLong();
    return match.captured(1) == u"-" ? -seconds : seconds;
}

struct Rule {
    QString frequency;
    int interval = 1;
    int count = 0; // 0 for no limit.
    std::optional<QDateTime> until;
    QList<std::pair<int, int>> byDay; // (nth, weekday 1 to 7), nth 0 for every one.
    QList<int> byMonthDay;
};

// "MO,-1FR" as (nth, weekday) pairs.
QList<std::pair<int, int>> weekdaysOf(const QString& setting) {
    static const QStringList days{u"MO"_s, u"TU"_s, u"WE"_s, u"TH"_s, u"FR"_s, u"SA"_s, u"SU"_s};
    static const QRegularExpression dayPattern(u"^([+-]?\\d{1,2})?(MO|TU|WE|TH|FR|SA|SU)$"_s);
    QList<std::pair<int, int>> result;
    for (const QString& day : setting.split(u',')) {
        const auto match = dayPattern.match(day);
        if (match.hasMatch()) {
            result.append(
                {match.captured(1).toInt(), static_cast<int>(days.indexOf(match.captured(2))) + 1});
        }
    }
    return result;
}

// The end that UNTIL gives: a date alone ends after that whole day.
std::optional<QDateTime> untilOf(const QString& setting, const QString& zone) {
    const auto until = whenOf(setting, zone, false);
    if (!until) {
        return std::nullopt;
    }
    return until->date ? until->time.addDays(1).addSecs(-1) : until->time;
}

std::optional<Rule> ruleOf(const QString& value, const QString& zone) {
    Rule rule;
    for (const QString& part : value.toUpper().split(u';', Qt::SkipEmptyParts)) {
        const QString key = part.section(u'=', 0, 0);
        const QString setting = part.section(u'=', 1);
        if (key == u"FREQ") {
            rule.frequency = setting;
        } else if (key == u"INTERVAL") {
            rule.interval = std::max(1, setting.toInt());
        } else if (key == u"COUNT") {
            rule.count = setting.toInt();
        } else if (key == u"UNTIL") {
            rule.until = untilOf(setting, zone);
        } else if (key == u"BYDAY") {
            rule.byDay = weekdaysOf(setting);
        } else if (key == u"BYMONTHDAY") {
            for (const QString& day : setting.split(u',')) {
                rule.byMonthDay.append(day.toInt());
            }
        }
    }
    static const QStringList known{u"DAILY"_s, u"WEEKLY"_s, u"MONTHLY"_s, u"YEARLY"_s};
    return known.contains(rule.frequency) ? std::optional(rule) : std::nullopt;
}

// The `nth` `weekday` of the month that starts on `first`; from the end when `nth` is below 0.
QDate nthWeekday(QDate first, int nth, int weekday) {
    if (nth > 0) {
        const int ahead = (weekday - first.dayOfWeek() + kDaysInWeek) % kDaysInWeek;
        const QDate day = first.addDays(ahead + (qint64{kDaysInWeek} * (nth - 1)));
        return day.month() == first.month() ? day : QDate();
    }
    const QDate last = first.addDays(first.daysInMonth() - 1);
    const int back = (last.dayOfWeek() - weekday + kDaysInWeek) % kDaysInWeek;
    const QDate day = last.addDays(-back - (qint64{kDaysInWeek} * (-nth - 1)));
    return day.month() == first.month() ? day : QDate();
}

// The days of one month that the rule picks.
QList<QDate> monthDays(const Rule& rule, QDate month, QDate start) {
    QList<QDate> result;
    for (const int day : rule.byMonthDay) {
        result.append(day > 0 ? QDate(month.year(), month.month(), day)
                              : month.addDays(month.daysInMonth() + day));
    }
    for (const auto& [nth, weekday] : rule.byDay) {
        if (nth != 0) {
            result.append(nthWeekday(month, nth, weekday));
            continue;
        }
        for (QDate day = month; day.month() == month.month(); day = day.addDays(1)) {
            if (day.dayOfWeek() == weekday) {
                result.append(day);
            }
        }
    }
    if (rule.byMonthDay.isEmpty() && rule.byDay.isEmpty()) {
        result.append(QDate(month.year(), month.month(), start.day()));
    }
    return result;
}

// The candidate days of the rule's `step`th period after the one of `start`.
QList<QDate> periodDays(const Rule& rule, QDate start, int step) {
    const int amount = step * rule.interval;
    if (rule.frequency == u"DAILY") {
        return {start.addDays(amount)};
    }
    if (rule.frequency == u"WEEKLY") {
        const QDate monday = start.addDays(1 - start.dayOfWeek() + (qint64{kDaysInWeek} * amount));
        QList<QDate> result;
        for (const auto& [nth, weekday] : rule.byDay) {
            result.append(monday.addDays(weekday - 1));
        }
        return result.isEmpty() ? QList<QDate>{monday.addDays(start.dayOfWeek() - 1)} : result;
    }
    if (rule.frequency == u"MONTHLY") {
        return monthDays(rule, QDate(start.year(), start.month(), 1).addMonths(amount), start);
    }
    return {QDate(start.year() + amount, start.month(), start.day())};
}

// The days the rule gives from `start`, in order, up to `last` or until COUNT runs out.
QList<QDate> datesOf(const Rule& rule, QDate start, QDate last) {
    QList<QDate> result;
    int counted = 0;
    for (int step = 0; step < kMostDates; ++step) {
        QList<QDate> days = periodDays(rule, start, step);
        std::ranges::sort(days);
        bool past = false;
        for (const QDate& day : std::as_const(days)) {
            const bool picked = rule.frequency != u"DAILY" || rule.byDay.isEmpty() ||
                                std::ranges::any_of(rule.byDay, [&day](const auto& by) {
                                    return by.second == day.dayOfWeek();
                                });
            if (!day.isValid() || day < start || !picked) {
                continue;
            }
            if (day > last || (rule.count > 0 && counted >= rule.count)) {
                past = true;
                break;
            }
            ++counted;
            result.append(day);
        }
        if (past || (days.isEmpty() && rule.frequency != u"MONTHLY")) {
            break;
        }
    }
    return result;
}

QString linkOf(const Component& event) {
    QString text;
    for (const QString& name : {u"X-GOOGLE-CONFERENCE"_s, u"X-MICROSOFT-SKYPETEAMSMEETINGURL"_s,
                                u"URL"_s, u"LOCATION"_s, u"DESCRIPTION"_s}) {
        text += event.text(name) + u'\n';
    }
    return meetingLinkIn(text);
}

// Only plain addresses: they go into a mailto link.
QStringList attendeesOf(const Component& event) {
    static const QRegularExpression address(u"^mailto:([^\\s@,;:?&%<>\"]+@[^\\s@,;:?&%<>\"]+)$"_s,
                                            QRegularExpression::CaseInsensitiveOption);
    QStringList result;
    for (const Property& property : event.properties) {
        const QString type = property.params.value(u"CUTYPE"_s).toUpper();
        const auto match = address.match(property.value.trimmed());
        if (property.name == u"ATTENDEE" && type != u"ROOM" && type != u"RESOURCE" &&
            match.hasMatch() && !result.contains(match.captured(1), Qt::CaseInsensitive)) {
            result.append(match.captured(1));
        }
    }
    return result;
}

// The same moment, as a key: UTC for times, the day for whole days.
QString keyOf(const QDateTime& time, bool date) {
    return date ? time.date().toString(Qt::ISODate) : time.toUTC().toString(Qt::ISODate);
}

QSet<QString> excludedOf(const Component& event, const QString& zone, bool date) {
    QSet<QString> result;
    for (const Property& property : event.properties) {
        if (property.name != u"EXDATE") {
            continue;
        }
        for (const QString& value : property.value.split(u',')) {
            const auto when = whenOf(
                value, property.params.value(u"TZID"_s, zone),
                date ||
                    property.params.value(u"VALUE"_s).compare(u"DATE", Qt::CaseInsensitive) == 0);
            if (when) {
                result.insert(keyOf(when->time, date));
            }
        }
    }
    return result;
}

// One event's occurrences in [from, to). `moved` holds "uid key" of occurrences moved elsewhere.
QList<CalendarEvent> occurrencesOf(const Component& event, const QSet<QString>& moved,
                                   const QDateTime& from, const QDateTime& to) {
    const auto start = whenOf(event.find(u"DTSTART"_s));
    if (!start || event.text(u"STATUS"_s).compare(u"CANCELLED", Qt::CaseInsensitive) == 0) {
        return {};
    }
    const QString zone = event.find(u"DTSTART"_s)->params.value(u"TZID"_s);
    qint64 length = start->date ? 86400 : 0;
    if (const auto end = whenOf(event.find(u"DTEND"_s))) {
        length = start->time.secsTo(end->time);
    } else if (const auto duration = secondsOf(event.text(u"DURATION"_s))) {
        length = *duration;
    }
    const CalendarEvent base{.uid = event.text(u"UID"_s),
                             .summary = event.text(u"SUMMARY"_s),
                             .location = event.text(u"LOCATION"_s),
                             .start = start->time,
                             .end = start->time.addSecs(length),
                             .allDay = start->date,
                             .link = linkOf(event),
                             .notes = event.text(u"DESCRIPTION"_s).trimmed(),
                             .attendees = attendeesOf(event),
                             .calendar = {}};
    const auto overlaps = [&from, &to](const CalendarEvent& one) {
        return one.start < to && (one.end > from || (one.end == one.start && one.start >= from));
    };
    const Property* repeat = event.find(u"RRULE"_s);
    const auto rule = repeat == nullptr ? std::nullopt : ruleOf(repeat->value, zone);
    if (!rule || event.find(u"RECURRENCE-ID"_s) != nullptr) {
        return overlaps(base) ? QList<CalendarEvent>{base} : QList<CalendarEvent>();
    }
    const QSet<QString> excluded = excludedOf(event, zone, start->date);
    const QDate last = to.toTimeZone(start->time.timeZone()).date().addDays(1);
    QList<CalendarEvent> result;
    for (const QDate& day : datesOf(*rule, start->time.date(), last)) {
        CalendarEvent one = base;
        one.start = QDateTime(day, start->time.time(), start->time.timeZone());
        if (rule->until && one.start > *rule->until) {
            break;
        }
        one.end = one.start.addSecs(length);
        const QString key = keyOf(one.start, one.allDay);
        if (!excluded.contains(key) && !moved.contains(one.uid + u' ' + key) && overlaps(one)) {
            result.append(one);
        }
    }
    return result;
}

} // namespace

QList<CalendarEvent> eventsIn(const QString& ics, const QDateTime& from, const QDateTime& to) {
    const QList<Component> events = eventsOf(ics);
    QSet<QString> moved;
    for (const Component& event : events) {
        if (const auto original = whenOf(event.find(u"RECURRENCE-ID"_s))) {
            moved.insert(event.text(u"UID"_s) + u' ' + keyOf(original->time, original->date));
        }
    }
    QList<CalendarEvent> result;
    for (const Component& event : events) {
        result += occurrencesOf(event, moved, from, to);
    }
    std::ranges::stable_sort(result, {}, &CalendarEvent::start);
    return result;
}

QString meetingLinkIn(const QString& text) {
    static const QRegularExpression address(u"https://[^\\s<>\"'()\\[\\]]+"_s,
                                            QRegularExpression::CaseInsensitiveOption);
    static const QStringList services{
        u"meet.google.com"_s, u"zoom.us"_s,       u"zoomgov.com"_s,   u"teams.microsoft.com"_s,
        u"teams.live.com"_s,  u"webex.com"_s,     u"meet.jit.si"_s,   u"whereby.com"_s,
        u"gotomeeting.com"_s, u"meet.goto.com"_s, u"bluejeans.com"_s, u"chime.aws"_s,
        u"around.co"_s,       u"meet.lync.com"_s, u"skype.com"_s,     u"discord.gg"_s};
    for (const QRegularExpressionMatch& match : address.globalMatch(text)) {
        QString link = match.captured();
        while (!link.isEmpty() && QStringView(u".,;:!?>").contains(link.back())) {
            link.chop(1);
        }
        const QString host = QUrl(link).host().toLower();
        if (std::ranges::any_of(services, [&host](const QString& service) {
                return host == service || host.endsWith(u'.' + service);
            })) {
            return link;
        }
    }
    return {};
}

} // namespace daylayer::core
