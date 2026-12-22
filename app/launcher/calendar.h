// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/calendar/calendar_source.h"
#include "core/calendar/ical.h"
#include "core/calendar/planning.h"

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QThreadPool>
#include <QTimer>
#include <QVariantList>
#include <QtQmlIntegration>

#include <functional>
#include <memory>

class QDBusMessage;

namespace daylayer::app {

// The events of the calendars that GNOME has, through Evolution's data server, and of the user's
// .ics files (CMD-060, CMD-061). It reads only while the Calendar feature is on, keeps what it
// read in memory only, and writes nothing but an event the user confirmed (add()).
class Calendar : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in C++")
    // GNOME's calendars, for the settings: [{id, name, color}].
    Q_PROPERTY(QVariantList calendars READ calendars NOTIFY changed)
    // Why the next meeting is not in the top bar though the user wants it there; mostly empty.
    Q_PROPERTY(QString barProblem READ barProblem NOTIFY barProblemChanged)

public:
    static constexpr int kDaysAhead = 60;

    Calendar();
    ~Calendar() override;
    Calendar(const Calendar&) = delete;
    Calendar& operator=(const Calendar&) = delete;
    Calendar(Calendar&&) = delete;
    Calendar& operator=(Calendar&&) = delete;

    // Reads everything again, or forgets it when the feature is off. changed() follows.
    Q_INVOKABLE void refresh();
    // The same, unless that was less than a minute ago.
    void refreshIfOld();

    // From today on, in order of their start.
    [[nodiscard]] const QList<core::CalendarEvent>& events() const { return m_events; }
    // Meetings about to start or just started, as the user set it (CMD-063).
    [[nodiscard]] QList<core::CalendarEvent> soon() const;
    // Meetings that are not over yet; whole days do not count.
    [[nodiscard]] QList<core::CalendarEvent> upcoming() const;
    // Whether there is anything to read: GNOME's calendars or a file.
    [[nodiscard]] bool isAvailable() const { return m_available; }

    [[nodiscard]] QVariantList calendars() const;
    [[nodiscard]] QString barProblem() const { return m_barProblem; }
    void setBarProblem(const QString& problem) {
        if (problem != m_barProblem) {
            m_barProblem = problem;
            emit barProblemChanged();
        }
    }
    [[nodiscard]] QList<core::CalendarSource> writable() const;
    // Puts an event into one of GNOME's calendars. `done` gets a problem, or nothing.
    void add(const QString& calendarId, const core::NewEvent& event,
             const std::function<void(const QString&)>& done);

signals:
    void changed();
    void barProblemChanged();

private:
    Q_SLOT void onNotificationAction(uint id, const QString& action);

    struct Text {
        QString calendar;
        QString ics;
        QString file; // Read instead of `ics` when not empty.
    };
    // One reading of everything. A later one takes its place.
    struct Reading {
        QList<Text> texts;
        int waiting = 0; // Calendars that have not answered yet.
    };

    using Done = std::function<void(const QDBusMessage&)>;
    void call(const QDBusMessage& message, const Done& done);
    // Opens a calendar. `use` gets the bus name and path to call, empty when that failed.
    void open(const QString& id, const std::function<void(const QString&, const QString&)>& use);
    void readSources(const std::shared_ptr<Reading>& reading, const QDBusMessage& reply);
    void readCalendar(const std::shared_ptr<Reading>& reading, const core::CalendarSource& source);
    void parse(const std::shared_ptr<Reading>& reading);
    void remind();
    void notify(const core::CalendarEvent& event);

    QList<core::CalendarSource> m_sources;
    QList<core::CalendarEvent> m_events;
    std::shared_ptr<Reading> m_reading;
    QElapsedTimer m_read;
    bool m_available = false;
    QString m_barProblem;
    QTimer m_tick; // Runs only while there are reminders.
    QSet<QString> m_reminded;
    QHash<uint, QString> m_links; // Of notifications, by their id.
    QThreadPool m_threads;
};

} // namespace daylayer::app
