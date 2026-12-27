// SPDX-License-Identifier: GPL-3.0-or-later
// The palette's calendar: My schedule, the next meeting, new events and free times.
#include "core/answers/answers.h"
#include "core/calendar/planning.h"
#include "launch.h"
#include "launcher.h"
#include "palette.h"
#include "palette_model.h"
#include "preferences.h"
#include "sources.h"

#include <QDir>
#include <QLocale>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <optional>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;

QString dayText(QDate day) {
    const QDate today = QDate::currentDate();
    if (day == today) {
        return sources::tr("Today");
    }
    if (day == today.addDays(1)) {
        return sources::tr("Tomorrow");
    }
    return QLocale().toString(day, day.year() == today.year() ? u"dddd d MMMM"_s
                                                              : u"dddd d MMMM yyyy"_s);
}

QString clockText(const QDateTime& time) {
    return QLocale().toString(time.time(), QLocale::ShortFormat);
}

QString timeText(const core::CalendarEvent& event) {
    return event.allDay ? sources::tr("All day")
                        : clockText(event.start) + u" – "_s + clockText(event.end);
}

QString details(const core::CalendarEvent& event) {
    QStringList lines{dayText(event.start.date()) + u", "_s + timeText(event)};
    const auto add = [&lines](const QString& name, const QString& value) {
        if (!value.isEmpty()) {
            lines << name + u": "_s + value;
        }
    };
    add(sources::tr("Where"), event.location);
    add(sources::tr("Call"), event.link);
    add(sources::tr("With"), event.attendees.join(u", "));
    add(sources::tr("Calendar"), event.calendar);
    if (!event.notes.isEmpty()) {
        lines << QString() << event.notes;
    }
    return lines.join(u'\n');
}

// The app that opens calendar files, or nothing.
std::optional<sources::InstalledEntry> calendarApp() {
    bool ok = false;
    const QString id =
        launch::output({u"xdg-mime"_s, u"query"_s, u"default"_s, u"text/calendar"_s}, ok);
    const QList<sources::InstalledEntry> all = sources::desktopEntries();
    const auto found = std::ranges::find(all, id, &sources::InstalledEntry::id);
    return ok && found != all.end() ? std::optional(*found) : std::nullopt;
}

QString showInCalendarApp(QDate day) {
    const auto app = calendarApp();
    if (!app) {
        return sources::tr("No calendar app is installed.");
    }
    QStringList command = core::execArguments(app->entry, app->entry.exec);
    if (app->id == u"org.gnome.Calendar.desktop") {
        command << u"--date"_s << day.toString(Qt::ISODate);
    }
    return launch::start(command);
}

// Hands the event to the calendar app as a file; the app asks before it keeps it.
QString openInCalendarApp(const core::NewEvent& event) {
    const auto app = calendarApp();
    if (!app) {
        return sources::tr("No calendar app is installed.");
    }
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QSaveFile file(folder + u"/event.ics"_s);
    const QString text = u"BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//Daylayer//EN\r\n"_s +
                         core::eventText(event, QUuid::createUuid().toString(QUuid::WithoutBraces),
                                         QDateTime::currentDateTime()) +
                         u"END:VCALENDAR\r\n"_s;
    if (!QDir().mkpath(folder) || !file.open(QIODevice::WriteOnly) ||
        !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) ||
        file.write(text.toUtf8()) < 0 || !file.commit()) {
        return sources::tr("Could not write the event.");
    }
    return launch::start(
        core::execArguments(app->entry, app->entry.exec, QUrl::fromLocalFile(file.fileName())));
}

} // namespace

QString Launcher::startsText(const core::CalendarEvent& event) {
    const qint64 left = QDateTime::currentDateTime().secsTo(event.start);
    constexpr qint64 kMinute = 60;
    if (left <= 0) {
        return tr("now");
    }
    // Rounded up: "in 1 min" until it starts.
    const qint64 minutes = (left + kMinute - 1) / kMinute;
    return tr("in %1").arg(core::timeSpan(static_cast<double>(minutes * kMinute)));
}

PaletteItem Launcher::eventItem(const core::CalendarEvent& event) {
    const PaletteAction show{.title = tr("Show the details"),
                             .icon = u"info"_s,
                             .run =
                                 [this, event] {
                                     showText(event.summary, details(event), event.calendar);
                                     return QString();
                                 },
                             .after = After::Stay};
    PaletteItem row =
        item({}, event.summary.isEmpty() ? tr("No title") : event.summary.simplified(),
             event.link.isEmpty() ? u"icon:calendar"_s : u"icon:webcam"_s, {show});
    if (!event.link.isEmpty()) {
        const PaletteAction join{.title = tr("Join the call"), .icon = u"webcam"_s, .run = [event] {
                                     return launch::open(QUrl(event.link));
                                 }};
        // Enter joins a call that is on or near; for a later one it shows what it is about.
        constexpr qint64 kNear = 3600;
        const bool near = QDateTime::currentDateTime().secsTo(event.start) <= kNear;
        row.actions.insert(near ? 0 : 1, join);
        row.actions << sources::copyAction(tr("Copy the link"), event.link);
    }
    row.actions << sources::copyAction(tr("Copy the details"),
                                       event.summary + u'\n' + details(event))
                << PaletteAction{
                       .title = tr("Open in the calendar app"),
                       .icon = u"calendar"_s,
                       .run = [day = event.start.date()] { return showInCalendarApp(day); }};
    if (!event.attendees.isEmpty()) {
        QUrl mail;
        mail.setScheme(u"mailto"_s);
        mail.setPath(event.attendees.join(u','));
        mail.setQuery(u"subject="_s + QString::fromLatin1(QUrl::toPercentEncoding(event.summary)),
                      QUrl::StrictMode);
        row.actions << PaletteAction{.title = tr("Email everyone invited"),
                                     .icon = u"text"_s,
                                     .run = [mail] { return launch::open(mail); }}
                    << sources::copyAction(tr("Copy their addresses"), event.attendees.join(u", "));
    }
    row.subtitle = timeText(event);
    if (!event.location.isEmpty() && event.location != event.link) {
        row.subtitle += u"  ·  "_s + event.location.simplified();
    }
    row.kind = event.calendar;
    row.keywords = {event.location, event.calendar, event.attendees.join(u' ')};
    row.text = details(event);
    return row;
}

QList<PaletteItem> Launcher::soonRows() {
    QList<PaletteItem> result;
    if (!preferences::extensionOn(u"calendar"_s)) {
        return result;
    }
    for (const core::CalendarEvent& event : m_calendar.soon()) {
        PaletteItem row = eventItem(event);
        row.kind = startsText(event);
        result << row;
    }
    return result;
}

QList<PaletteItem> Launcher::scheduleRows() {
    if (m_calendar.events().isEmpty() && !m_calendar.isAvailable()) {
        PaletteItem connectOne =
            item({}, tr("Connect a calendar"), u"icon:plus"_s,
                 {{.title = tr("Open"), .icon = u"play"_s, .run = [] {
                       return launch::start({u"gnome-control-center"_s, u"online-accounts"_s});
                   }}});
        connectOne.subtitle = tr("Google, Microsoft 365 and others, in GNOME's Online Accounts");
        PaletteItem addFile = item({}, tr("Add a calendar file"), u"icon:folder"_s,
                                   {{.title = tr("Open"), .icon = u"sliders"_s, .run = [this] {
                                         emit settingsWanted(u"calendar"_s);
                                         return QString();
                                     }}});
        addFile.subtitle = tr("An .ics file, in Daylayer's settings");
        return {connectOne, addFile};
    }
    if (m_calendar.events().isEmpty()) {
        return {item({}, tr("Nothing in the next %1 days.").arg(Calendar::kDaysAhead),
                     u"icon:info"_s, {})};
    }
    QList<PaletteItem> result;
    const QList<core::CalendarEvent> upcoming = m_calendar.upcoming();
    if (!upcoming.isEmpty()) {
        PaletteItem next = eventItem(upcoming.constFirst());
        next.section = tr("Next");
        next.kind = startsText(upcoming.constFirst());
        next.subtitle = dayText(upcoming.constFirst().start.date()) + u", "_s + next.subtitle;
        result << next;
    }
    for (const core::CalendarEvent& event : m_calendar.events()) {
        PaletteItem row = eventItem(event);
        row.section = dayText(std::max(event.start.date(), QDate::currentDate()));
        result << row;
    }
    return result;
}

QList<PaletteItem> Launcher::newEventRows(const QString& query) {
    const auto event = core::parseNewEvent(query, QDateTime::currentDateTime());
    if (!event) {
        return {item({},
                     tr("Such as “Lunch tomorrow 13:00; Cafe Roma; sam@example.com; notes: "
                        "bring the plan”"),
                     u"icon:info"_s, {})};
    }
    PaletteItem row = item({}, event->title, u"icon:calendar"_s, {});
    row.subtitle = dayText(event->start.date()) + u", "_s +
                   (event->allDay ? tr("all day")
                                  : clockText(event->start) + u" – "_s + clockText(event->end));
    if (!event->location.isEmpty()) {
        row.subtitle += u"  ·  "_s + event->location;
    }
    if (!event->guests.isEmpty()) {
        row.subtitle += u"  ·  "_s + tr("with %1").arg(event->guests.join(u", "));
    }
    if (calendarApp()) {
        row.actions << PaletteAction{.title = tr("Open in the calendar app"),
                                     .icon = u"calendar"_s,
                                     .run = [event] { return openInCalendarApp(*event); }};
    }
    // Written only after the palette has asked (After::Confirm).
    for (const core::CalendarSource& calendar : m_calendar.writable()) {
        row.actions << PaletteAction{
            .title = event->guests.isEmpty()
                         ? tr("Add it to %1").arg(calendar.name)
                         : tr("Add it to %1, which may invite the guests").arg(calendar.name),
            .icon = u"plus"_s,
            .run =
                [this, event, calendar] {
                    m_calendar.add(calendar.id, *event,
                                   [title = event->title, calendar](const QString& problem) {
                                       launch::notify(
                                           problem.isEmpty()
                                               ? tr("Added to %1").arg(calendar.name)
                                               : tr("Not added to %1").arg(calendar.name),
                                           problem.isEmpty() ? title : problem);
                                   });
                    return QString();
                },
            .after = After::Confirm};
    }
    if (row.actions.isEmpty()) {
        row.subtitle = tr("No calendar app and no calendar of yours was found.");
    }
    return {row};
}

QString Launcher::freeTimesText() const {
    constexpr int kDays = 5;
    const QTime kOpens(9, 0);
    const QTime kCloses(18, 0);
    QStringList lines;
    QDate day;
    for (const core::FreeTime& free : core::freeTimes(
             m_calendar.events(), QDateTime::currentDateTime(), kDays, kOpens, kCloses)) {
        const QString span = clockText(free.start) + u" – "_s + clockText(free.end);
        if (free.start.date() == day) {
            lines.last() += u", "_s + span;
        } else {
            day = free.start.date();
            lines << QLocale().toString(day, u"dddd d MMMM"_s) + u": "_s + span;
        }
    }
    return lines.join(u'\n');
}

QList<PaletteItem> Launcher::calendarCommands() {
    QList<PaletteItem> result;
    result << pageCommand(u"schedule"_s, u"calendar"_s,
                          {u"calendar agenda meetings events today week"_s},
                          {.title = tr("My schedule"),
                           .placeholder = tr("Search events, places and people"),
                           .items = [this](const QString&) { return scheduleRows(); }});
    result << pageCommand(u"new-event"_s, u"plus"_s,
                          {u"calendar create add meeting appointment block time"_s},
                          {.title = tr("New event"),
                           .placeholder = tr("What and when: Lunch with Sam tomorrow 13:00"),
                           .items = [this](const QString& query) { return newEventRows(query); },
                           .filtered = false});
    PaletteItem free = item(u"palette.free-times"_s, tr("Copy my free times"), u"icon:clipboard"_s,
                            {{.title = tr("Copy"), .icon = u"clipboard"_s, .run = [this] {
                                  // Without a calendar every hour would look free.
                                  if (!m_calendar.isAvailable()) {
                                      return tr("No calendars were found.");
                                  }
                                  const QString text = freeTimesText();
                                  if (text.isEmpty()) {
                                      return tr("No free half hour in the next five weekdays.");
                                  }
                                  launch::copy(text);
                                  return QString();
                              }}});
    free.subtitle = tr("The next five weekdays, 9:00 to 18:00");
    free.keywords = {u"calendar availability when available"_s};
    result << free;
    return result;
}

} // namespace daylayer::app
