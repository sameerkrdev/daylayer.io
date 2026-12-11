// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/capture/audio_mixer.h"
#include "core/capture/record_clock.h"
#include "options.h"

extern "C" {
#include <libavutil/pixfmt.h>
}

#include <array>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

namespace daylayer::recorder {

[[nodiscard]] std::int64_t monotonicUs();

// A picture: tightly packed rows, or, with `jpeg`, a JPEG file.
struct Picture {
    std::vector<std::uint8_t> bytes;
    int width = 0;
    int height = 0;
    AVPixelFormat format = AV_PIX_FMT_NONE;
    bool jpeg = false;
    std::size_t screen = 0; // Which of Options::screens it is from.
    std::int64_t timeUs = 0;
};

enum class Source : std::uint8_t { Screen, Webcam, Microphone, SystemAudio };

// What the PipeWire thread hands to the main thread; hold `mutex` to use it.
struct Inbox {
    std::mutex mutex;
    std::condition_variable ready; // A picture arrived.
    std::deque<Picture> screens;
    std::deque<Picture> webcam; // The newest one only.
    core::RecordClock clock;
    std::vector<core::AudioMixer> mixers{1}; // One for each of Options::soundTracks().
    std::size_t screensLeft = 0;             // Screens and windows that are still shared.
    std::array<bool, 4> muted{};             // By Source.
    std::array<bool, 4> heard{};             // By Source: something came from it.
    std::array<bool, 4> failed{};            // By Source.
    std::uint64_t dropped = 0;

    [[nodiscard]] bool& hasHeard(Source source) {
        return heard.at(static_cast<std::size_t>(source));
    }
    [[nodiscard]] bool& hasFailed(Source source) {
        return failed.at(static_cast<std::size_t>(source));
    }
};

// The PipeWire streams. Screens come over the portal's connection (fd 3), which reaches nothing
// but the screens the user shared; the webcam and sound come over the session's own connection.
class Streams {
public:
    Streams(const Options& options, Inbox& inbox);
    ~Streams();
    Streams(const Streams&) = delete;
    Streams& operator=(const Streams&) = delete;
    Streams(Streams&&) = delete;
    Streams& operator=(Streams&&) = delete;

    bool start();
    void stop();

    // Prints "webcam<tab>name<tab>description" and "microphone..." lines; 0 on success.
    static int listDevices();

private:
    struct Connection;
    std::unique_ptr<Connection> m_connection;
};

} // namespace daylayer::recorder
