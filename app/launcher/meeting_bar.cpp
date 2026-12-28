// SPDX-License-Identifier: GPL-3.0-or-later
#include "meeting_bar.h"

#include "calendar.h"
#include "companion.h"
#include "core/calendar/planning.h"
#include "preferences.h"

#include <QDateTime>

#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

MeetingBar::MeetingBar(Calendar& calendar, Companion& companion)
    : m_calendar(calendar), m_companion(companion) {
    m_tick.setInterval(15s);
    connect(&m_tick, &QTimer::timeout, this, &MeetingBar::update);
    // A changed setting makes the calendar read again, too.
    connect(&calendar, &Calendar::changed, this, &MeetingBar::update);
    connect(&companion, &Companion::came, this, [this] {
        m_shown.clear(); // It has forgotten it.
        update();
    });
}

QString MeetingBar::words() const {
    const qint64 before = preferences::calendarBarBefore() * 60LL;
    constexpr qint64 kAfter = 10LL * 60; // Then the one after it is of more use.
    const QDateTime now = QDateTime::currentDateTime();
    for (const core::CalendarEvent& event : m_calendar.upcoming()) {
        const qint64 left = now.secsTo(event.start);
        if (left <= before && left > -kAfter) {
            const bool named = preferences::calendarInBarTitle() && !event.summary.isEmpty();
            return core::meetingWords(named ? event.summary : tr("Meeting"), event.start, now);
        }
    }
    return {};
}

void MeetingBar::update() {
    const bool on = preferences::calendarInBar() && preferences::extensionOn(u"calendar"_s);
    if (on && !m_tick.isActive()) {
        m_tick.start();
    } else if (!on) {
        m_tick.stop();
    }
    if (!on || !Companion::isRunning()) {
        m_calendar.setBarProblem(on ? tr("Not shown: Daylayer's GNOME extension is not running.")
                                    : QString());
        if (m_shown.isEmpty() || !Companion::isRunning()) {
            m_shown.clear();
            return;
        }
    }
    const QString now = on ? words() : QString();
    if (now == m_shown) {
        return;
    }
    m_shown = now;
    m_companion.setMeeting(now, [this](bool known) {
        m_calendar.setBarProblem(known ? QString()
                                       : tr("Not shown yet: log out and in once, so that GNOME "
                                            "loads the new Daylayer extension."));
        if (!known) {
            m_shown.clear();
        }
    });
}

} // namespace daylayer::app
