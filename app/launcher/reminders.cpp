// SPDX-License-Identifier: GPL-3.0-or-later
#include "reminders.h"

#include "launch.h"
#include "sources.h"

#include <QLocale>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;

constexpr qint64 kMinutesPerHour = 60;

QDateTime timeOf(const core::PaletteStore::Entry& entry) {
    return QDateTime::fromString(entry.value, Qt::ISODate);
}

// "17:30", or with the date when that is not today; seconds only for short timers.
QString timeText(const QDateTime& time) {
    const QDateTime now = QDateTime::currentDateTime();
    if (time.date() != now.date()) {
        return QLocale().toString(time, u"ddd d MMM HH:mm"_s);
    }
    constexpr qint64 kShort = 600;
    return time.toString(now.secsTo(time) < kShort ? u"HH:mm:ss"_s : u"HH:mm"_s);
}

QString timeLeft(const QDateTime& time) {
    const qint64 seconds = std::max<qint64>(0, QDateTime::currentDateTime().secsTo(time));
    const qint64 minutes = seconds / 60;
    if (minutes == 0) {
        return sources::tr("in %1 s").arg(seconds);
    }
    return minutes < kMinutesPerHour ? sources::tr("in %1 min").arg(minutes)
                                     : sources::tr("in %1 h %2 min")
                                           .arg(minutes / kMinutesPerHour)
                                           .arg(minutes % kMinutesPerHour);
}

} // namespace

Reminders::Reminders(core::PaletteStore& store) : m_store(store) {
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &Reminders::check);
    m_timer.start(0); // After the app has started.
}

void Reminders::check() {
    const QDateTime now = QDateTime::currentDateTime();
    const QList<core::PaletteStore::Entry> entries = m_store.reminders();
    qint64 wait = -1;
    for (const core::PaletteStore::Entry& entry : entries) {
        const qint64 left = now.msecsTo(timeOf(entry));
        if (left <= 0) {
            launch::notify(sources::tr("Time is up"), entry.name, true);
            m_store.removeReminder(entry);
            emit changed();
        } else {
            wait = wait < 0 ? left : std::min(wait, left);
        }
    }
    if (wait >= 0) {
        // Timers stand still while the computer sleeps, so look at the clock now and then.
        constexpr qint64 kLongestWait = 30'000;
        m_timer.start(static_cast<int>(std::min(wait, kLongestWait)));
    }
}

QList<PaletteItem> Reminders::answers(const QString& query) {
    const auto reminder = core::parseReminder(query, QDateTime::currentDateTime());
    if (!reminder) {
        return {};
    }
    const QString text = reminder->text.isEmpty() ? sources::tr("Timer") : reminder->text;
    const core::PaletteStore::Entry entry{.name = text,
                                          .value = reminder->at.toString(Qt::ISODate)};
    const PaletteItem result = item(
        {}, sources::tr("Remind you at %1: %2").arg(timeText(reminder->at), text), u"icon:bell"_s,
        {{.title = sources::tr("Remind me"), .icon = u"bell"_s, .run = [this, entry] {
              m_store.addReminder(entry);
              check();
              return QString();
          }}});
    return {result};
}

QList<PaletteItem> Reminders::list() {
    QList<core::PaletteStore::Entry> entries = m_store.reminders();
    std::ranges::sort(entries, {}, timeOf);
    QList<PaletteItem> result;
    for (const core::PaletteStore::Entry& entry : std::as_const(entries)) {
        PaletteItem row = item({}, entry.name, u"icon:bell"_s,
                               {{.title = sources::tr("Remove"),
                                 .icon = u"trash"_s,
                                 .run =
                                     [this, entry] {
                                         m_store.removeReminder(entry);
                                         emit changed();
                                         return QString();
                                     },
                                 .after = PaletteAction::After::Stay}});
        row.subtitle = timeText(timeOf(entry));
        row.kind = timeLeft(timeOf(entry));
        result.append(row);
    }
    if (result.isEmpty()) {
        result.append(
            item({}, sources::tr("None. Type “timer 10 min tea” or “remind me at 17:30 to call”."),
                 u"icon:info"_s, {}));
    }
    return result;
}

} // namespace daylayer::app
