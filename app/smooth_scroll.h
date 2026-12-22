// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ui/momentum.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QTimer>
#include <QWindow>

class QWheelEvent;

namespace daylayer::app {

// Lets every list and page glide on after two fingers left the touchpad, as macOS does by itself:
// on Linux Qt stops at once. It sends the windows the events they would get there. Install it on
// the application.
class SmoothScroll : public QObject {
    Q_OBJECT

public:
    explicit SmoothScroll(QObject* parent = nullptr);

    // A notch of a mouse wheel moves the page over a longer time. Call it before the first window.
    static void smoothWheel();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool begin(QWindow* window, const QWheelEvent& last);
    void go();
    void stop();
    void send(QPoint delta, Qt::ScrollPhase phase);

    core::Momentum m_momentum;
    QTimer m_timer;
    QElapsedTimer m_since;
    QPointer<QWindow> m_window;
    QPointF m_position;
    QPointF m_globalPosition;
    quint64 m_left = 0; // When the fingers left, in the time of the events.
    bool m_sending = false;
};

} // namespace daylayer::app
