// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QPoint>
#include <QPointF>

namespace daylayer::core {

// How a page glides on after the fingers left the touchpad. Times are in milliseconds, distances
// in pixels.
class Momentum {
public:
    void clear();
    // The fingers moved by `delta`.
    void add(qint64 at, QPointF delta);
    // The fingers left: whether they were fast enough to glide on.
    bool start(qint64 at);
    // How far it went since the last call. It is over once isOver().
    [[nodiscard]] QPoint step(qint64 at);
    [[nodiscard]] bool isOver() const { return m_over; }

private:
    struct Move {
        qint64 at = 0;
        QPointF delta;
    };
    QList<Move> m_moves;
    QPointF m_speed; // Pixels a millisecond when the fingers left.
    QPoint m_gone;   // Since then.
    qint64 m_started = 0;
    bool m_over = true;
};

} // namespace daylayer::core
