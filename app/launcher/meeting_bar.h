// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QTimer>

namespace daylayer::app {

class Calendar;
class Companion;

// The next meeting in GNOME's top bar, through the companion (NOT-081, NOT-082). Off at first.
class MeetingBar : public QObject {
    Q_OBJECT

public:
    MeetingBar(Calendar& calendar, Companion& companion);

private:
    void update();
    [[nodiscard]] QString words() const;

    Calendar& m_calendar;
    Companion& m_companion;
    QTimer m_tick; // Runs only while it is on.
    QString m_shown;
};

} // namespace daylayer::app
