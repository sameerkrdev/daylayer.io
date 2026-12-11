// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>

namespace daylayer::core {

// Where moments fall in a recording that can be paused: paused time is left out. Times are
// microseconds on one clock that never goes back.
class RecordClock {
public:
    void start(std::int64_t now) {
        m_start = now;
        m_resumed = now;
    }
    void pause(std::int64_t now) {
        if (isStarted() && !isPaused()) {
            m_paused = now;
        }
    }
    void resume(std::int64_t now) {
        if (isPaused()) {
            m_start += now - m_paused;
            m_resumed = now;
            m_paused = -1;
        }
    }
    [[nodiscard]] bool isStarted() const { return m_start >= 0; }
    [[nodiscard]] bool isPaused() const { return m_paused >= 0; }

    // The place in the recording of something that happened at `time`. Empty when that was
    // before the start or before the end of the last pause.
    [[nodiscard]] std::optional<std::int64_t> placeOf(std::int64_t time) const {
        if (!isStarted() || isPaused() || time < m_resumed) {
            return std::nullopt;
        }
        return time - m_start;
    }

    // How long the recording is at `now`.
    [[nodiscard]] std::int64_t length(std::int64_t now) const {
        return isStarted() ? (isPaused() ? m_paused : now) - m_start : 0;
    }

private:
    std::int64_t m_start = -1;
    std::int64_t m_resumed = 0;
    std::int64_t m_paused = -1;
};

} // namespace daylayer::core
