// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QStringList>

namespace daylayer::app {

// Pauses what plays while the user dictates (AI-152), over MPRIS as the media keys do, and goes on
// with the same players afterwards.
class MediaPause : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    void pause();
    void resume();

private:
    QStringList m_paused; // The players' names on the bus.
    bool m_wanted = false;
};

} // namespace daylayer::app
