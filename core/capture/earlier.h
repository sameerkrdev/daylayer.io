// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <deque>
#include <utility>

namespace daylayer::core {

// Copies of something that changes, to go back to how it was a moment ago. Times are
// microseconds on one clock that never goes back.
template <typename T> class Earlier {
public:
    static constexpr std::int64_t kAgeUs = 1000000; // How far to go back, at least.

    void keep(std::int64_t now, const T& value) {
        if (!m_kept.empty() && now - m_kept.back().first < kAgeUs / 2) {
            return;
        }
        m_kept.emplace_back(now, value);
        while (m_kept.size() > 1 && now - m_kept[1].first >= kAgeUs) {
            m_kept.pop_front();
        }
    }

    // Forgets the copies that are too new. Null when nothing was kept; the oldest one when
    // nothing is old enough.
    [[nodiscard]] const T* goBack() {
        if (m_kept.empty()) {
            return nullptr;
        }
        m_kept.resize(1);
        return &m_kept.front().second;
    }

private:
    std::deque<std::pair<std::int64_t, T>> m_kept; // Oldest first.
};

} // namespace daylayer::core
