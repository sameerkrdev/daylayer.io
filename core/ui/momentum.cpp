// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ui/momentum.h"

#include <algorithm>
#include <cmath>

namespace daylayer::core {

namespace {

constexpr qint64 kMemory = 100;   // The speed is that of the last moment.
constexpr qint64 kRested = 50;    // Fingers that rested before they left stop the page.
constexpr double kSlowing = 325;  // The speed falls to a third in this time, as on phones.
constexpr double kSlowest = 0.12; // Pixels a millisecond; slower does not glide on.
constexpr double kFastest = 6;
constexpr double kEnd = 0.02;

} // namespace

void Momentum::clear() {
    m_moves.clear();
    m_over = true;
}

void Momentum::add(qint64 at, QPointF delta) {
    m_moves.removeIf([at](const Move& move) { return move.at < at - kMemory; });
    m_moves.append({.at = at, .delta = delta});
}

bool Momentum::start(qint64 at) {
    m_over = true;
    if (m_moves.size() < 2 || at - m_moves.constLast().at > kRested) {
        return false;
    }
    // The first one only says when it began.
    const auto time = static_cast<double>(m_moves.constLast().at - m_moves.constFirst().at);
    QPointF way;
    for (qsizetype i = 1; i < m_moves.size(); ++i) {
        way += m_moves.at(i).delta;
    }
    if (time <= 0) {
        return false;
    }
    m_speed = way / time;
    // Fingers are never quite straight; the page is.
    (std::abs(m_speed.x()) > std::abs(m_speed.y()) ? m_speed.ry() : m_speed.rx()) = 0;
    const double speed = std::abs(m_speed.x() + m_speed.y());
    if (speed < kSlowest) {
        return false;
    }
    m_speed *= std::min(1.0, kFastest / speed);
    m_gone = {};
    m_started = at;
    m_over = false;
    return true;
}

QPoint Momentum::step(qint64 at) {
    if (m_over) {
        return {};
    }
    const double left = std::exp(-static_cast<double>(at - m_started) / kSlowing);
    m_over = std::abs(m_speed.x() + m_speed.y()) * left < kEnd;
    const QPoint now = (m_speed * kSlowing * (1 - left)).toPoint();
    const QPoint step = now - m_gone;
    m_gone = now;
    return step;
}

} // namespace daylayer::core
