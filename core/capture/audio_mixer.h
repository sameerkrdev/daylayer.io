// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <span>

namespace daylayer::core {

// Adds sound sources together on one timeline. Samples are interleaved stereo at kRate; a
// "moment" counts sample pairs from the start of the recording. A source that is silent, late
// or gone leaves silence, so the sound always stays in step with the picture.
class AudioMixer {
public:
    static constexpr int kRate = 48000;
    static constexpr std::size_t kChannels = 2;
    static constexpr std::size_t kSources = 2;

    // Samples from `source` that began at `moment`. Moments are measured when the samples
    // arrive, so they jitter: one close to the end of the last samples means "right after them".
    // shortcut: a sound device whose clock drifts jumps by kSlack when it is that far off;
    // resample it to the recording's clock if such jumps are heard in long recordings.
    void add(std::size_t source, std::int64_t moment, std::span<const float> samples) {
        std::int64_t& next = m_next.at(source);
        const std::int64_t start = next >= 0 && std::llabs(moment - next) <= kSlack ? next : moment;
        const auto count = static_cast<std::int64_t>(samples.size() / kChannels);
        next = start + count;
        const std::int64_t late = std::max<std::int64_t>(0, m_taken - start);
        if (late >= count || next - m_taken > kLongest) {
            return;
        }
        const auto skip = static_cast<std::size_t>(late) * kChannels;
        const auto offset = static_cast<std::size_t>(start + late - m_taken) * kChannels;
        const std::span<const float> rest = samples.subspan(skip);
        if (m_mix.size() < offset + rest.size()) {
            m_mix.resize(offset + rest.size());
        }
        std::size_t i = offset;
        for (const float sample : rest) {
            m_mix[i++] += sample;
        }
    }

    // Moves the next samples of the mix into `out`.
    void take(std::span<float> out) {
        for (float& sample : out) {
            sample = 0;
            if (!m_mix.empty()) {
                sample = std::clamp(m_mix.front(), -1.0F, 1.0F);
                m_mix.pop_front();
            }
        }
        m_taken += static_cast<std::int64_t>(out.size() / kChannels);
    }

    // The moment that the next take() starts at.
    [[nodiscard]] std::int64_t taken() const { return m_taken; }

private:
    static constexpr std::int64_t kSlack = kRate / 10;
    static constexpr std::int64_t kLongest = std::int64_t{kRate} * 10; // If nobody takes any.

    std::array<std::int64_t, kSources> m_next{-1, -1};
    std::deque<float> m_mix;
    std::int64_t m_taken = 0;
};

} // namespace daylayer::core
