// SPDX-License-Identifier: GPL-3.0-or-later
#include "calendar.h"

#include "launch.h"
#include "preferences.h"
#include "sources.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QMap>
#include <QUuid>

#include <algorithm>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;

constexpr auto kTick = 30s;
constexpr auto kFresh = 1min;
constexpr auto kReadAgain = 5min; // While there are reminders.
constexpr int kTimeoutMs = 8000;
constexpr qint64 kMinute = 60;
constexpr qint64 kStillSoon = 10 * kMinute; // After a meeting has started.
constexpr qint64 kMaxFile = 20'000'000;

const QString kSources = u"org.gnome.evolution.dataserver.Sources5"_s;
const QString kFactory = u"org.gnome.evolution.dataserver.Calendar8"_s;
const QString kCalendar = u"org.gnome.evolution.dataserver.Calendar"_s;
const QString kNotifications = u"org.freedesktop.Notifications"_s;

QStringList linesOf(const QString& setting) {
    QStringList result;
    for (const QString& line : setting.split(u'\n')) {
        if (!line.trimmed().isEmpty()) {
            result.append(line.trimmed());
        }
    }
    return result;
}

QString readFile(const QString& path) {
    QFile file(path);
    return file.size() <= kMaxFile && file.open(QIODevice::ReadOnly)
               ? QString::fromUtf8(file.readAll())
               : QString();
}

QString keyOf(const core::CalendarEvent& event) {
    return event.uid + u' ' + event.start.toUTC().toString(Qt::ISODate);
}

bool failed(const QDBusMessage& reply) {
    return reply.type() != QDBusMessage::ReplyMessage;
}

} // namespace

Calendar::Calendar() {
    qDBusRegisterMetaType<Interfaces>();
    qDBusRegisterMetaType<Objects>();
    m_threads.setMaxThreadCount(1);
    m_tick.setInterval(kTick);
    connect(&m_tick, &QTimer::timeout, this, [this] {
        if (m_read.durationElapsed() > kReadAgain) {
            refresh();
        } else {
            remind();
        }
    });
}

Calendar::~Calendar() {
    m_threads.waitForDone();
}

// NOLINTBEGIN(clang-analyzer-cplusplus.NewDeleteLeaks): the calendar is the watcher's parent.
void Calendar::call(const QDBusMessage& message, const Done& done) {
    auto* watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(message, kTimeoutMs), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [done](QDBusPendingCallWatcher* finished) {
                finished->deleteLater();
                done(finished->reply());
            });
}
// NOLINTEND(clang-analyzer-cplusplus.NewDeleteLeaks)

void Calendar::refresh() {
    m_reading.reset(); // What an earlier reading still brings is left aside.
    if (!preferences::extensionOn(u"calendar"_s)) {
        m_tick.stop();
        m_reminded.clear();
        if (!m_events.isEmpty() || !m_sources.isEmpty()) {
            m_events.clear();
            m_sources.clear();
            emit changed();
        }
        return;
    }
    if (preferences::calendarRemind() > 0 || preferences::calendarInBar()) {
        m_tick.start();
    } else {
        m_tick.stop();
    }
    m_read.start();
    m_reading = std::make_shared<Reading>();
    for (QString path : linesOf(preferences::calendarFiles())) {
        if (path.startsWith(u"~/")) {
            path.replace(0, 1, QDir::homePath());
        }
        m_reading->texts.append(
            {.calendar = QFileInfo(path).completeBaseName(), .ics = {}, .file = path});
    }
    call(QDBusMessage::createMethodCall(
             kSources, u"/org/gnome/evolution/dataserver/SourceManager"_s,
             u"org.freedesktop.DBus.ObjectManager"_s, u"GetManagedObjects"_s),
         [this, reading = m_reading](const QDBusMessage& reply) { readSources(reading, reply); });
}

void Calendar::refreshIfOld() {
    if (!m_read.isValid() || m_read.durationElapsed() > kFresh ||
        !preferences::extensionOn(u"calendar"_s)) {
        refresh();
    }
}

void Calendar::readSources(const std::shared_ptr<Reading>& reading, const QDBusMessage& reply) {
    if (reading != m_reading) {
        return;
    }
    m_available = !failed(reply) || !reading->texts.isEmpty();
    m_sources.clear();
    const auto objects = qdbus_cast<Objects>(reply.arguments().value(0));
    for (const Interfaces& interfaces : objects) {
        const QVariantMap source = interfaces.value(u"org.gnome.evolution.dataserver.Source"_s);
        const auto calendar = core::calendarSource(source.value(u"UID"_s).toString(),
                                                   source.value(u"Data"_s).toString());
        // Those hidden in GNOME stay hidden here.
        if (calendar && calendar->shown) {
            m_sources.append(*calendar);
        }
    }
    std::ranges::sort(m_sources, {}, &core::CalendarSource::name);
    const QStringList off = linesOf(preferences::calendarsOff());
    reading->waiting = 1; // This function.
    for (const core::CalendarSource& source : std::as_const(m_sources)) {
        if (!off.contains(source.id)) {
            ++reading->waiting;
            readCalendar(reading, source);
        }
    }
    if (--reading->waiting == 0) {
        parse(reading);
    }
}

void Calendar::open(const QString& id,
                    const std::function<void(const QString&, const QString&)>& use) {
    QDBusMessage ask = QDBusMessage::createMethodCall(
        kFactory, u"/org/gnome/evolution/dataserver/CalendarFactory"_s,
        u"org.gnome.evolution.dataserver.CalendarFactory"_s, u"OpenCalendar"_s);
    ask << id;
    call(ask, [this, use](const QDBusMessage& reply) {
        const QString path = reply.arguments().value(0).toString();
        const QString service = reply.arguments().value(1).toString();
        if (failed(reply) || path.isEmpty()) {
            use({}, {});
            return;
        }
        call(QDBusMessage::createMethodCall(service, path, kCalendar, u"Open"_s),
             [use, service, path](const QDBusMessage& opened) {
                 // An account that cannot be reached still has what it kept.
                 Q_UNUSED(opened)
                 use(service, path);
             });
    });
}

void Calendar::readCalendar(const std::shared_ptr<Reading>& reading,
                            const core::CalendarSource& source) {
    const auto finish = [this, reading] {
        if (--reading->waiting == 0 && reading == m_reading) {
            parse(reading);
        }
    };
    open(source.id, [this, reading, finish, name = source.name](const QString& service,
                                                                const QString& path) {
        if (service.isEmpty()) {
            finish();
            return;
        }
        // shortcut: an occurrence moved out of this range is still shown at its old time; ask for
        // the whole calendar if users meet that.
        const auto time = [](const QDateTime& when) {
            return u"(make-time \"%1\")"_s.arg(when.toUTC().toString(u"yyyyMMdd'T'HHmmss'Z'"_s));
        };
        constexpr int kDaysBack = 31;
        const QDateTime now = QDateTime::currentDateTime();
        QDBusMessage ask =
            QDBusMessage::createMethodCall(service, path, kCalendar, u"GetObjectList"_s);
        ask << u"(occur-in-time-range? %1 %2)"_s.arg(time(now.addDays(-kDaysBack)),
                                                     time(now.addDays(kDaysAhead)));
        call(ask, [this, reading, finish, name, service, path](const QDBusMessage& reply) {
            reading->texts.append({.calendar = name,
                                   .ics = reply.arguments().value(0).toStringList().join(u'\n'),
                                   .file = {}});
            call(QDBusMessage::createMethodCall(service, path, kCalendar, u"Close"_s),
                 [](const QDBusMessage&) {});
            finish();
        });
    });
}

// Away from this thread: a file may hold many years.
void Calendar::parse(const std::shared_ptr<Reading>& reading) {
    const QDateTime today(QDate::currentDate(), QTime(0, 0));
    m_threads.start([this, reading, texts = reading->texts, today,
                     wholeDays = preferences::calendarWholeDays()] {
        QList<core::CalendarEvent> events;
        for (const Text& text : texts) {
            QList<core::CalendarEvent> found =
                core::eventsIn(text.file.isEmpty() ? text.ics : readFile(text.file), today,
                               today.addDays(kDaysAhead));
            for (core::CalendarEvent& event : found) {
                if (event.allDay && !wholeDays) {
                    continue;
                }
                event.calendar = text.calendar;
                event.start = event.start.toLocalTime();
                event.end = event.end.toLocalTime();
                events.append(event);
            }
        }
        std::ranges::stable_sort(events, {}, &core::CalendarEvent::start);
        QMetaObject::invokeMethod(this, [this, reading, events] {
            if (reading == m_reading) {
                m_events = events;
                emit changed();
                remind();
            }
        });
    });
}

QList<core::CalendarEvent> Calendar::upcoming() const {
    const QDateTime now = QDateTime::currentDateTime();
    QList<core::CalendarEvent> result = m_events;
    const bool onlyCalls = preferences::calendarOnlyCalls();
    result.removeIf([&now, onlyCalls](const core::CalendarEvent& event) {
        return event.allDay || event.end <= now || (event.link.isEmpty() && onlyCalls);
    });
    return result;
}

QList<core::CalendarEvent> Calendar::soon() const {
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 before = preferences::calendarBefore() * kMinute;
    QList<core::CalendarEvent> result = upcoming();
    result.removeIf([&now, before](const core::CalendarEvent& event) {
        return before <= 0 || now.secsTo(event.start) > before ||
               event.start.secsTo(now) > kStillSoon;
    });
    return result;
}

void Calendar::remind() {
    const qint64 before = preferences::calendarRemind() * kMinute;
    const QDateTime now = QDateTime::currentDateTime();
    if (before <= 0 || !preferences::extensionOn(u"calendar"_s)) {
        return;
    }
    for (const core::CalendarEvent& event : upcoming()) {
        const qint64 left = now.secsTo(event.start);
        if (left > 0 && left <= before && !m_reminded.contains(keyOf(event))) {
            m_reminded.insert(keyOf(event));
            notify(event);
        }
    }
}

void Calendar::notify(const core::CalendarEvent& event) {
    QDBusMessage ask = QDBusMessage::createMethodCall(
        kNotifications, u"/org/freedesktop/Notifications"_s, kNotifications, u"Notify"_s);
    QStringList text{QLocale().toString(event.start.time(), QLocale::ShortFormat)};
    if (!event.location.isEmpty() && event.location != event.link) {
        text << event.location.simplified();
    }
    const QStringList actions =
        event.link.isEmpty() ? QStringList() : QStringList{u"join"_s, sources::tr("Join")};
    ask << u"Daylayer"_s << 0U << QStringLiteral(DAYLAYER_APP_ID) << event.summary.simplified()
        << text.join(u", ").toHtmlEscaped() << actions
        << QVariantMap{{u"desktop-entry"_s, QStringLiteral(DAYLAYER_APP_ID)}} << -1;
    // Connecting again changes nothing.
    QDBusConnection::sessionBus().connect(kNotifications, u"/org/freedesktop/Notifications"_s,
                                          kNotifications, u"ActionInvoked"_s, this,
                                          SLOT(onNotificationAction(uint, QString)));
    call(ask, [this, link = event.link](const QDBusMessage& reply) {
        if (!failed(reply) && !link.isEmpty()) {
            m_links.insert(reply.arguments().value(0).toUInt(), link);
        }
    });
}

// The signal comes for every app's notifications.
void Calendar::onNotificationAction(uint id, const QString& action) {
    if (const QString link = m_links.take(id); action == u"join" && !link.isEmpty()) {
        if (const QString problem = launch::open(QUrl(link)); !problem.isEmpty()) {
            launch::notify(sources::tr("Could not join the call"), problem);
        }
    }
}

QVariantList Calendar::calendars() const {
    QVariantList result;
    for (const core::CalendarSource& source : m_sources) {
        result.append(QVariantMap{
            {u"id"_s, source.id}, {u"name"_s, source.name}, {u"color"_s, source.color}});
    }
    return result;
}

QList<core::CalendarSource> Calendar::writable() const {
    QList<core::CalendarSource> result = m_sources;
    result.removeIf([](const core::CalendarSource& source) { return !source.writable; });
    return result;
}

void Calendar::add(const QString& calendarId, const core::NewEvent& event,
                   const std::function<void(const QString&)>& done) {
    const QString text = core::eventText(event, QUuid::createUuid().toString(QUuid::WithoutBraces),
                                         QDateTime::currentDateTime());
    open(calendarId, [this, text, done](const QString& service, const QString& path) {
        if (service.isEmpty()) {
            done(sources::tr("The calendar could not be opened."));
            return;
        }
        QDBusMessage ask =
            QDBusMessage::createMethodCall(service, path, kCalendar, u"CreateObjects"_s);
        ask << QStringList{text} << 0U;
        call(ask, [this, done](const QDBusMessage& reply) {
            done(failed(reply) ? reply.errorMessage() : QString());
            refresh();
        });
    });
}

} // namespace daylayer::app
