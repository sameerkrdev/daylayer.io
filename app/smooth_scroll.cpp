// SPDX-License-Identifier: GPL-3.0-or-later
#include "smooth_scroll.h"

#include <QCoreApplication>
#include <QWheelEvent>

#include <chrono>

namespace daylayer::app {

using namespace std::chrono_literals;

SmoothScroll::SmoothScroll(QObject* parent) : QObject(parent) {
    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.setInterval(12ms);
    connect(&m_timer, &QTimer::timeout, this, &SmoothScroll::go);
}

void SmoothScroll::smoothWheel() {
    constexpr auto kName = "QT_QUICK_FLICKABLE_WHEEL_DECELERATION"; // Qt's own is 15000.
    if (!qEnvironmentVariableIsSet(kName)) {
        qputenv(kName, "4000");
    }
}

bool SmoothScroll::eventFilter(QObject* watched, QEvent* event) {
    if (m_sending || !watched->isWindowType()) {
        return false;
    }
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::KeyPress:
    case QEvent::TouchBegin:
        stop();
        return false;
    case QEvent::Wheel:
        break;
    default:
        return false;
    }
    const auto& wheel = dynamic_cast<const QWheelEvent&>(*event);
    const auto at = static_cast<qint64>(wheel.timestamp());
    if (wheel.phase() == Qt::ScrollEnd) {
        return begin(qobject_cast<QWindow*>(watched), wheel);
    }
    stop();
    if (wheel.phase() == Qt::ScrollBegin || wheel.phase() == Qt::NoScrollPhase) {
        m_momentum.clear();
    }
    // Not with Ctrl, which makes things larger.
    if (wheel.phase() != Qt::NoScrollPhase && wheel.modifiers() == Qt::NoModifier) {
        m_momentum.add(at, wheel.pixelDelta());
    }
    return false;
}

// Holds the end of the scrolling back until the page came to rest.
bool SmoothScroll::begin(QWindow* window, const QWheelEvent& last) {
    if (!m_momentum.start(static_cast<qint64>(last.timestamp()))) {
        return false;
    }
    m_window = window;
    m_position = last.position();
    m_globalPosition = last.globalPosition();
    m_left = last.timestamp();
    m_since.start();
    m_timer.start();
    return true;
}

void SmoothScroll::go() {
    const QPoint delta = m_momentum.step(static_cast<qint64>(m_left) + m_since.elapsed());
    if (!delta.isNull()) {
        send(delta, Qt::ScrollMomentum);
    }
    if (m_momentum.isOver() || m_window.isNull() || !m_window->isVisible()) {
        stop();
    }
}

void SmoothScroll::stop() {
    if (m_timer.isActive()) {
        m_timer.stop();
        m_momentum.clear();
        send({}, Qt::ScrollEnd);
    }
}

void SmoothScroll::send(QPoint delta, Qt::ScrollPhase phase) {
    if (m_window.isNull()) {
        return;
    }
    constexpr int kAngle = 8; // An angle's unit is an eighth of a degree.
    QWheelEvent event(m_position, m_globalPosition, delta, delta * kAngle, Qt::NoButton,
                      Qt::NoModifier, phase, false, Qt::MouseEventSynthesizedBySystem);
    event.setTimestamp(m_left + static_cast<quint64>(m_since.elapsed()));
    m_sending = true;
    QCoreApplication::sendEvent(m_window, &event);
    m_sending = false;
}

} // namespace daylayer::app
