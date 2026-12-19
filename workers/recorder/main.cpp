// SPDX-License-Identifier: GPL-3.0-or-later
// daylayer-recorder: records screens, a webcam and sound into a fragmented MP4 (ADR 0007, ADR
// 0011). kUsage below lists its options. The parent passes the portal's PipeWire connection as
// fd 3 when there are screens.
//
// It prints "recording", with the video's size as "recording 1920x1080", when the recording begins,
// after everything asked for has delivered. On stdin it takes "mute microphone on", "mute
// system-audio off", "webcam X,Y,WIDTH,HEIGHT" (as --webcam-place counts) and, with
// --hideable, "hide on", one a line.
// With --scroll it prints "size WIDTH HEIGHT" when the picture has grown, "lost" when the screen
// shows nothing that continues it, "found" when it does again and "full" when it cannot grow.
// SIGTERM or SIGINT finishes the file. SIGUSR1 pauses and SIGUSR2 resumes; paused time is left
// out. Exit code 0 means the file is complete; kNoWebcam and the like say what is missing.

#include "core/capture/earlier.h"
#include "core/capture/scroll_stitcher.h"
#include "encoder.h"
#include "options.h"
#include "streams.h"

#include <pipewire/pipewire.h>

extern "C" {
#include <libavutil/log.h>
}

#include <poll.h>
#include <sys/prctl.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <mutex>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace daylayer::recorder;
using daylayer::core::AudioMixer;
using daylayer::core::PixelRect;

constexpr const char* kUsage =
    "usage: daylayer-recorder --output FILE [what] [how]\n"
    "       daylayer-recorder --list-devices\n"
    "       daylayer-recorder --preview WEBCAM   (pictures on stdout)\n"
    "       daylayer-recorder --scroll on --output FILE --screen ... [--crop ...] [--fps ...]\n"
    "                                            (one tall picture of what scrolls by; FILE is\n"
    "                                             like a --layer file)\n"
    "what:  --screen NODE,X,Y,WIDTH,HEIGHT       (logical pixels; 0,0,0,0 for a window;\n"
    "                                             PipeWire connection on fd 3; repeatable)\n"
    "       --crop X,Y,WIDTH,HEIGHT              (a part of the screens)\n"
    "       --hideable on|off                    (\"hide on\" on stdin keeps the screens' last\n"
    "                                             picture while all else goes on)\n"
    "       --separate-tracks on|off             (also the microphone and the computer's sound\n"
    "                                             each on its own)\n"
    "       --webcam NAME|default  --microphone NAME|default  --system-audio on|off\n"
    "       --webcam-place X,Y,WIDTH,HEIGHT,rounded|circle|rectangle\n"
    "                                            (X and Y 0 to 1000; WIDTH and HEIGHT in\n"
    "                                             10000ths of the video's width)\n"
    "       --layer X,Y,WIDTH,HEIGHT,FILE        (a picture on the video, from the bottom up;\n"
    "                                             10000ths of the video's width, X and Y of its\n"
    "                                             width and height; FILE: width and height as\n"
    "                                             32-bit numbers, then BGRA pixels)\n"
    "       --webcam-layer N                     (how many pictures lie under the webcam)\n"
    "how:   --fps 1..240  --max-height PIXELS  --codec h264|hevc|av1  --quality 10..40\n"
    "       --encoder auto|software\n";

// Exit codes; the parent tells the user (app/capture_controller.cpp).
constexpr int kFailed = 1;
constexpr int kBadUsage = 2;
constexpr int kNoWebcam = 10;
constexpr int kNoMicrophone = 11;
constexpr int kNoSystemAudio = 12;
constexpr int kNoLayer = 13;

constexpr std::int64_t kUsPerSecond = 1000000;
constexpr std::int64_t kStartTimeoutUs = 8 * kUsPerSecond; // Some webcams take seconds.
// Sound is encoded this late, so that slow sources still get into the mix.
constexpr std::int64_t kSoundDelayUs = kUsPerSecond / 4;
// A picture that does not change is written this often, so that players and the file keep up.
constexpr std::int64_t kRepeatUs = kUsPerSecond;
// With --hideable, pictures go into the recording this late: "hide on" arrives up to about
// 0.1 s after what it hides.
// shortcut: this keeps 0.2 s of raw pictures, 400 MB at 4K and 60 a second; encode them first
// and drop the packets if that is too much.
constexpr std::int64_t kHideLagUs = kUsPerSecond / 5;
constexpr int kBytesPerPixel = 4;
constexpr int kMaxOpaque = 255;
constexpr double kRounding = 0.12; // Corner radius of the webcam, as a part of its height.
constexpr std::int64_t kLastPicturesUs = kUsPerSecond / 5; // To catch up after a scroll shot.
constexpr int kPreviewWidth = 480;
constexpr std::int64_t kPreviewIntervalUs = kUsPerSecond / 15;

// Set by signals; a signal handler can only reach globals.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::atomic<bool> stopRequested{false};
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::atomic<bool> pauseRequested{false};
static_assert(std::atomic<bool>::is_always_lock_free,
              "signal handlers may only touch lock-free atomics");

void onSignal(int signal) {
    if (signal == SIGUSR1 || signal == SIGUSR2) {
        pauseRequested = signal == SIGUSR1;
    } else {
        stopRequested = true;
    }
}

// A picture file from the parent: width and height (32 bits each), then BGRA pixels.
std::optional<Picture> readLayer(const std::string& path) {
    constexpr std::int32_t kMaxSide = 8192;
    std::ifstream file(path, std::ios::binary);
    std::array<std::int32_t, 2> size{};
    if (!file.read(reinterpret_cast<char*>(size.data()), sizeof(size))) {
        return std::nullopt;
    }
    const auto [width, height] = size;
    if (width < 1 || height < 1 || width > kMaxSide || height > kMaxSide) {
        return std::nullopt;
    }
    Picture picture{.bytes = std::vector<std::uint8_t>(static_cast<std::size_t>(width) *
                                                       static_cast<std::size_t>(height) *
                                                       kBytesPerPixel),
                    .width = width,
                    .height = height,
                    .format = AV_PIX_FMT_BGRA};
    if (!file.read(reinterpret_cast<char*>(picture.bytes.data()),
                   static_cast<std::streamsize>(picture.bytes.size()))) {
        return std::nullopt;
    }
    return picture;
}

// "webcam X,Y,WIDTH,HEIGHT" from the parent, as --webcam-place counts.
daylayer::core::WebcamPlace webcamPlaceOf(const std::array<int, 4>& numbers, bool circle) {
    return {.x = numbers[0] / kPlaceSteps,
            .y = numbers[1] / kPlaceSteps,
            .width = std::max(1, numbers[2]) / kSizeSteps,
            .height = std::max(1, numbers[3]) / kSizeSteps,
            .circle = circle};
}

// The pictures of the recording: screens, or the webcam alone, with the webcam on top.
class Canvas {
public:
    explicit Canvas(const Options& options)
        : m_options(options), m_webcamPlace(options.webcamPlace) {}

    [[nodiscard]] const Picture& picture() const { return m_picture; }
    [[nodiscard]] bool isReady() const {
        return m_options.screens.empty()
                   ? !m_picture.bytes.empty()
                   : std::ranges::none_of(m_screens,
                                          [](const Picture& p) { return p.bytes.empty(); }) &&
                         (m_options.webcam.empty() || m_webcamSeen);
    }

    [[nodiscard]] bool hasWebcam() const {
        return m_webcamSeen || (m_options.screens.empty() && !m_picture.bytes.empty());
    }

    // Before the recording begins: keeps the newest picture of each screen.
    void keep(Picture&& picture) {
        const std::size_t screen = picture.screen;
        m_screens.at(screen) = std::move(picture);
    }

    // Fixes the size of the recording, from the pictures kept.
    void begin() {
        if (m_options.screens.empty()) {
            return;
        }
        const PixelRect whole = wholeArea();
        const bool single = m_screens.size() == 1;
        for (std::size_t i = 0; i < m_screens.size(); ++i) {
            const PixelRect part = screenPart(i);
            if (!part.isEmpty()) {
                m_scale = std::max(m_scale, m_screens[i].width / static_cast<double>(part.width));
            }
        }
        m_picture.format = m_screens.front().format;
        if (m_options.screens.front().area.isEmpty()) {
            layOutWindows();
        } else {
            m_picture.width = single ? m_screens.front().width : scaled(whole.width);
            m_picture.height = single ? m_screens.front().height : scaled(whole.height);
        }
        clear();
        for (Picture& screen : m_screens) {
            place(std::exchange(screen, {}));
        }
        setWebcamPlace(m_webcamPlace);
    }

    // `place` has the webcam's new place and size.
    void setWebcamPlace(const daylayer::core::WebcamPlace& place) {
        m_webcamPlace = place;
        m_webcamArea = daylayer::core::webcamRect(m_picture.width, m_picture.height, m_webcamPlace);
        if (m_webcamArea.width != m_webcam.width || m_webcamArea.height != m_webcam.height) {
            m_webcam = {};
            if (!m_webcamRaw.bytes.empty()) {
                setWebcam(m_webcamRaw);
            }
        }
    }

    // Pictures on the recording, from the bottom up; Options::webcamLayer of them lie under
    // the webcam.
    void addLayer(const daylayer::core::LayerPlace& place, Picture&& picture) {
        m_layers.push_back({.place = place, .source = std::move(picture), .fitted = {}});
    }

    void place(Picture&& screen) {
        if (m_screens.size() == 1 && screen.width == m_picture.width &&
            screen.height == m_picture.height && screen.format == m_picture.format) {
            m_picture = std::move(screen);
            return;
        }
        const PixelRect target = targetOf(screen);
        Picture fitted{.bytes = {},
                       .width = target.width,
                       .height = target.height,
                       .format = m_picture.format};
        if (m_converter.convert(screen, fitted)) {
            copyRows(fitted, target, m_picture);
        }
    }

    // Shows `picture` in place of the screens, or black.
    void hide(const Picture* picture) {
        if (picture != nullptr) {
            m_picture = *picture;
        } else {
            clear();
        }
    }

    // Returns false for a picture that could not be read.
    bool setWebcam(const Picture& webcam) {
        if (m_options.screens.empty()) {
            m_picture.format = AV_PIX_FMT_BGR0;
            return m_converter.convert(webcam, m_picture);
        }
        m_webcamSeen = true;
        if (&webcam != &m_webcamRaw) {
            m_webcamRaw = webcam; // For a change of its size.
        }
        m_webcam = {.bytes = {},
                    .width = m_webcamArea.width,
                    .height = m_webcamArea.height,
                    .format = m_picture.format};
        // Not begun yet: there is no size to make it.
        return m_webcamArea.isEmpty() || m_webcamConverter.convert(webcam, m_webcam);
    }

    // Puts the pictures and the webcam on the screens' picture; uncover() takes them off again.
    void cover() {
        const auto webcam = [this] {
            if (m_webcam.bytes.empty() || m_webcam.width != m_webcamArea.width) {
                return;
            }
            double radius = m_options.webcamRounded ? m_webcamArea.height * kRounding : 0;
            if (m_webcamPlace.circle) {
                radius = m_webcamArea.height / 2.0;
            }
            const PixelRect& area = m_webcamArea;
            paint(area, m_webcam, [&](int x, int y, const std::uint8_t* /*pixel*/) {
                return static_cast<int>(std::lround(
                    daylayer::core::roundedCoverage(x, y, area.width, area.height, radius) *
                    kMaxOpaque));
            });
        };
        const std::size_t under = std::min(m_options.webcamLayer, m_layers.size());
        for (std::size_t i = 0; i < m_layers.size(); ++i) {
            if (i == under) {
                webcam();
            }
            Layer& layer = m_layers[i];
            const PixelRect area =
                daylayer::core::layerRect(m_picture.width, m_picture.height, layer.place);
            if (area.width != layer.fitted.width || area.height != layer.fitted.height) {
                // RGB0 pictures get RGBA layers: the same order, with the alpha in the fourth byte.
                layer.fitted = {.bytes = {},
                                .width = area.width,
                                .height = area.height,
                                .format = m_picture.format == AV_PIX_FMT_RGB0 ? AV_PIX_FMT_RGBA
                                                                              : AV_PIX_FMT_BGRA};
                if (!m_layerConverter.convert(layer.source, layer.fitted)) {
                    layer.fitted = {};
                    continue;
                }
            }
            paint(area, layer.fitted, [](int /*x*/, int /*y*/, const std::uint8_t* pixel) {
                return static_cast<int>(pixel[kBytesPerPixel - 1]);
            });
        }
        if (under >= m_layers.size()) {
            webcam();
        }
    }
    void uncover() {
        for (const auto& [area, bytes] : std::ranges::reverse_view(m_under)) {
            const std::size_t rowBytes = bytesOf(area.width);
            for (int row = 0; row < area.height; ++row) {
                std::memcpy(at(area.x, area.y + row),
                            bytes.data() + (rowBytes * static_cast<std::size_t>(row)), rowBytes);
            }
        }
        m_under.clear();
    }

private:
    struct Layer {
        daylayer::core::LayerPlace place;
        Picture source; // BGRA.
        Picture fitted; // As large as it is on the recording.
    };

    static std::size_t bytesOf(int pixels) {
        return static_cast<std::size_t>(pixels) * kBytesPerPixel;
    }

    // Lays `top`, as large as `area`, on the picture; `opacity(x, y, pixel)` says how much of
    // each of its pixels shows, 0 to kMaxOpaque. What it covers is kept for uncover(). Parts
    // outside the picture are left out.
    // shortcut: one pixel at a time on the CPU; pictures over most of a 1080p60 video drop about
    // a fifth of the frames (2026-12-12), a logo none. Use SIMD or a thread if that matters.
    void paint(const PixelRect& area, const Picture& top, const auto& opacity) {
        const int left = std::max(area.x, 0);
        const int topRow = std::max(area.y, 0);
        const int right = std::min(area.x + area.width, m_picture.width);
        const int bottom = std::min(area.y + area.height, m_picture.height);
        if (left >= right || topRow >= bottom || top.width != area.width ||
            top.height != area.height) {
            return;
        }
        const PixelRect shown{
            .x = left, .y = topRow, .width = right - left, .height = bottom - topRow};
        const std::size_t rowBytes = bytesOf(shown.width);
        std::vector<std::uint8_t>& kept =
            m_under.emplace_back(shown, std::vector<std::uint8_t>{}).second;
        kept.resize(rowBytes * static_cast<std::size_t>(shown.height));
        for (int row = 0; row < shown.height; ++row) {
            const int y = shown.y - area.y + row;
            std::uint8_t* to = at(shown.x, shown.y + row);
            const std::uint8_t* from = top.bytes.data() +
                                       (bytesOf(top.width) * static_cast<std::size_t>(y)) +
                                       bytesOf(shown.x - area.x);
            std::memcpy(kept.data() + (rowBytes * static_cast<std::size_t>(row)), to, rowBytes);
            for (int x = 0; x < shown.width; ++x) {
                const std::uint8_t* pixel = from + bytesOf(x);
                const int alpha = opacity(shown.x - area.x + x, y, pixel);
                std::uint8_t* under = to + bytesOf(x);
                if (alpha == 0) {
                    continue; // Most pixels of a logo or a round webcam's corners.
                }
                if (alpha == kMaxOpaque) {
                    std::memcpy(under, pixel, kBytesPerPixel - 1);
                    continue;
                }
                for (int byte = 0; byte < kBytesPerPixel - 1; ++byte) {
                    under[byte] = static_cast<std::uint8_t>(
                        ((pixel[byte] * alpha) + (under[byte] * (kMaxOpaque - alpha))) /
                        kMaxOpaque);
                }
            }
        }
    }
    std::uint8_t* at(int x, int y) {
        return m_picture.bytes.data() + (bytesOf(m_picture.width) * static_cast<std::size_t>(y)) +
               bytesOf(x);
    }
    [[nodiscard]] int scaled(int length) const {
        return static_cast<int>(std::lround(length * m_scale));
    }
    void clear() {
        m_picture.bytes.assign(
            bytesOf(m_picture.width) * static_cast<std::size_t>(m_picture.height), 0);
    }

    // Windows have no place on the desktop: they go in a grid, each as large as the largest.
    void layOutWindows() {
        int width = 0;
        int height = 0;
        for (const Picture& window : m_screens) {
            width = std::max(width, window.width + (window.width % 2));
            height = std::max(height, window.height + (window.height % 2));
        }
        const auto count = static_cast<int>(m_screens.size());
        const auto columns = static_cast<int>(std::ceil(std::sqrt(count)));
        for (int i = 0; i < count; ++i) {
            m_cells.push_back({.x = (i % columns) * width,
                               .y = (i / columns) * height,
                               .width = width,
                               .height = height});
        }
        m_picture.width = columns * width;
        m_picture.height = m_cells.back().y + height;
    }

    // The part of the desktop in the recording, in logical pixels; empty for a window.
    [[nodiscard]] PixelRect wholeArea() const {
        if (!m_options.crop.isEmpty()) {
            return m_options.crop;
        }
        PixelRect all = m_options.screens.front().area;
        for (const Options::Screen& screen : m_options.screens) {
            const PixelRect& area = screen.area;
            const int right = std::max(all.x + all.width, area.x + area.width);
            const int bottom = std::max(all.y + all.height, area.y + area.height);
            all.x = std::min(all.x, area.x);
            all.y = std::min(all.y, area.y);
            all.width = right - all.x;
            all.height = bottom - all.y;
        }
        return all;
    }
    // The part of one screen in the recording, in logical pixels of the desktop.
    [[nodiscard]] PixelRect screenPart(std::size_t screen) const {
        const PixelRect area = m_options.screens.at(screen).area;
        const PixelRect whole = wholeArea();
        const int x = std::max(area.x, whole.x);
        const int y = std::max(area.y, whole.y);
        return {.x = x,
                .y = y,
                .width = std::min(area.x + area.width, whole.x + whole.width) - x,
                .height = std::min(area.y + area.height, whole.y + whole.height) - y};
    }
    // Where a screen's picture goes: its place on the desktop or, for a window, inside its cell.
    // One window alone fills the recording whatever its size becomes.
    PixelRect targetOf(const Picture& screen) {
        const PixelRect whole = wholeArea();
        const PixelRect part = screenPart(screen.screen);
        if (!part.isEmpty()) {
            const PixelRect target{.x = scaled(part.x - whole.x),
                                   .y = scaled(part.y - whole.y),
                                   .width = scaled(part.width),
                                   .height = scaled(part.height)};
            return {.x = target.x,
                    .y = target.y,
                    .width = std::min(target.width, m_picture.width - target.x),
                    .height = std::min(target.height, m_picture.height - target.y)};
        }
        const PixelRect& cell = m_cells.at(screen.screen);
        const std::vector<std::uint8_t> blank(bytesOf(cell.width), 0);
        for (int row = 0; row < cell.height; ++row) {
            std::ranges::copy(blank, at(cell.x, cell.y + row));
        }
        const double room = std::min(cell.width / static_cast<double>(screen.width),
                                     cell.height / static_cast<double>(screen.height));
        const double fit = m_cells.size() > 1 ? std::min(room, 1.0) : room;
        const int width = std::clamp(static_cast<int>(screen.width * fit), 1, cell.width);
        const int height = std::clamp(static_cast<int>(screen.height * fit), 1, cell.height);
        return {.x = cell.x + ((cell.width - width) / 2),
                .y = cell.y + ((cell.height - height) / 2),
                .width = width,
                .height = height};
    }
    static void copyRows(const Picture& from, const PixelRect& target, Picture& to) {
        const std::size_t rowBytes = bytesOf(target.width);
        for (int row = 0; row < target.height; ++row) {
            std::memcpy(to.bytes.data() +
                            (bytesOf(to.width) * static_cast<std::size_t>(target.y + row)) +
                            bytesOf(target.x),
                        from.bytes.data() + (rowBytes * static_cast<std::size_t>(row)), rowBytes);
        }
    }

    const Options& m_options;
    Picture m_picture;
    std::vector<Picture> m_screens = std::vector<Picture>(m_options.screens.size());
    std::vector<PixelRect> m_cells; // Of windows.
    double m_scale = 0;             // Pixels of the recording per logical pixel.
    Converter m_converter;

    Picture m_webcam;
    Picture m_webcamRaw; // As it came.
    daylayer::core::WebcamPlace m_webcamPlace;
    PixelRect m_webcamArea;
    bool m_webcamSeen = false;
    Converter m_webcamConverter; // Apart, so that each keeps its scaler.
    std::vector<Layer> m_layers;
    Converter m_layerConverter;
    // What the webcam and the pictures cover, in the order they were laid.
    std::vector<std::pair<PixelRect, std::vector<std::uint8_t>>> m_under;
};

class Recorder {
public:
    explicit Recorder(const Options& options)
        : m_options(options), m_canvas(options), m_streams(options, m_inbox), m_encoder(options) {
        m_inbox.mixers.resize(options.soundTracks());
    }

    int run() {
        for (const Options::Layer& layer : m_options.layers) {
            std::optional<Picture> picture = readLayer(layer.file);
            if (!picture) {
                std::fprintf(stderr, "daylayer-recorder: cannot read a picture for the video\n");
                return kNoLayer;
            }
            m_canvas.addLayer(layer.place, std::move(*picture));
        }
        if (!m_streams.start()) {
            std::fprintf(stderr, "daylayer-recorder: cannot connect to PipeWire\n");
            return kFailed;
        }
        const std::int64_t deadline = monotonicUs() + kStartTimeoutUs;
        while (!stopRequested) {
            readCommands();
            const std::optional<std::int64_t> made = collect();
            if (!m_began) {
                if (isReady() && !pauseRequested) {
                    if (!begin()) {
                        return kFailed;
                    }
                } else if (const int code = missing(monotonicUs() > deadline); code != 0) {
                    return code;
                }
            } else if (!step(made)) {
                std::fprintf(stderr, "daylayer-recorder: encoding failed\n");
                m_encoder.finish();
                return kFailed;
            }
        }
        m_streams.stop();
        return m_began && finish() ? 0 : kFailed;
    }

private:
    // Follows the commands on stdin, without waiting for any.
    void readCommands() {
        pollfd input{.fd = m_inputOpen ? STDIN_FILENO : -1, .events = POLLIN, .revents = 0};
        std::array<char, 256> chunk{};
        while (m_inputOpen && poll(&input, 1, 0) > 0) {
            const ssize_t size = read(STDIN_FILENO, chunk.data(), chunk.size());
            m_inputOpen = size > 0;
            m_input.append(chunk.data(), static_cast<std::size_t>(std::max<ssize_t>(size, 0)));
        }
        for (auto end = m_input.find('\n'); end != std::string::npos; end = m_input.find('\n')) {
            follow(std::string_view(m_input).substr(0, end));
            m_input.erase(0, end + 1);
        }
    }

    void follow(std::string_view command) {
        constexpr std::string_view kWebcam = "webcam ";
        std::array<int, 4> place{};
        if (command.starts_with(kWebcam) && parseInts(command.substr(kWebcam.size()), ',', place)) {
            m_canvas.setWebcamPlace(webcamPlaceOf(place, m_options.webcamPlace.circle));
            m_dirty = true;
            return;
        }
        const bool on = command.ends_with(" on");
        if (command.starts_with("hide ") && m_options.hideable) {
            setHidden(on);
            return;
        }
        const std::scoped_lock lock(m_inbox.mutex);
        if (command.starts_with("mute microphone ")) {
            m_inbox.muted.at(static_cast<std::size_t>(Source::Microphone)) = on;
        } else if (command.starts_with("mute system-audio ")) {
            m_inbox.muted.at(static_cast<std::size_t>(Source::SystemAudio)) = on;
        }
    }

    // While hidden, the recording shows what the screens showed before. Not the newest picture:
    // a swipe to another workspace shows that one before the desktop tells.
    void setHidden(bool hidden) {
        if (hidden == m_hidden) {
            return;
        }
        m_hidden = hidden;
        if (hidden && m_began) {
            m_canvas.hide(m_earlier.goBack());
            m_dirty = true;
        } else if (m_unseen) {
            m_canvas.place(std::move(*m_unseen));
            m_dirty = true;
        }
        m_unseen.reset();
    }

    [[nodiscard]] std::int64_t lag() const {
        return m_options.hideable && m_began ? kHideLagUs : 0;
    }

    // The next picture that is old enough, after taking one from `arrived` to `waiting`.
    std::optional<Picture> next(std::deque<Picture>& arrived, std::deque<Picture>& waiting) const {
        if (!arrived.empty()) {
            waiting.push_back(std::move(arrived.front()));
            arrived.pop_front();
        }
        if (waiting.empty() || waiting.front().timeUs > monotonicUs() - lag()) {
            return std::nullopt;
        }
        Picture picture = std::move(waiting.front());
        waiting.pop_front();
        return picture;
    }

    // Waits for pictures and takes them. Returns when the newest screen picture was made, as a
    // place in the recording.
    std::optional<std::int64_t> collect() {
        using std::chrono::milliseconds;
        std::optional<Picture> screen;
        std::optional<Picture> webcam;
        std::optional<std::int64_t> made;
        {
            std::unique_lock lock(m_inbox.mutex);
            const bool busy =
                m_dirty || m_options.hasSound() || !m_lateScreens.empty() || !m_lateWebcam.empty();
            m_inbox.ready.wait_for(lock, milliseconds(busy ? 5 : 50), [this] {
                return !m_inbox.screens.empty() || !m_inbox.webcam.empty();
            });
            screen = next(m_inbox.screens, m_lateScreens);
            webcam = next(m_inbox.webcam, m_lateWebcam);
            if (screen && !m_hidden) {
                made = m_inbox.clock.placeOf(screen->timeUs);
            }
            if (m_inbox.hasFailed(Source::Screen)) {
                stopRequested = true; // The desktop ended the screen share.
            }
        }
        if (screen && m_began && m_hidden) {
            m_unseen = std::move(screen); // Shows when hiding ends, if nothing changes by then.
        } else if (screen) {
            m_began ? m_canvas.place(std::move(*screen)) : m_canvas.keep(std::move(*screen));
            m_dirty = true;
        }
        if (webcam && m_canvas.setWebcam(*webcam)) {
            m_dirty = true;
        }
        return made;
    }

    bool isReady() {
        const std::scoped_lock lock(m_inbox.mutex);
        return (!m_options.hasPicture() || m_canvas.isReady()) &&
               (m_options.microphone.empty() || m_inbox.hasHeard(Source::Microphone)) &&
               (!m_options.systemAudio || m_inbox.hasHeard(Source::SystemAudio));
    }

    // The exit code for what did not start; 0 when all of it may still start.
    int missing(bool timedOut) {
        const std::scoped_lock lock(m_inbox.mutex);
        const auto lost = [&](Source source, bool wanted, bool arrived) {
            return wanted && (m_inbox.hasFailed(source) || (timedOut && !arrived));
        };
        if (lost(Source::Webcam, !m_options.webcam.empty(), m_canvas.hasWebcam())) {
            return kNoWebcam;
        }
        if (lost(Source::Microphone, !m_options.microphone.empty(),
                 m_inbox.hasHeard(Source::Microphone))) {
            return kNoMicrophone;
        }
        if (lost(Source::SystemAudio, m_options.systemAudio,
                 m_inbox.hasHeard(Source::SystemAudio))) {
            return kNoSystemAudio;
        }
        return timedOut ? kFailed : 0;
    }

    bool begin() {
        m_canvas.begin();
        if (m_hidden) {
            m_canvas.hide(nullptr); // Nothing that may be shown came yet.
        }
        if (!m_encoder.open(m_options.hasPicture() ? &m_canvas.picture() : nullptr)) {
            return false;
        }
        {
            const std::scoped_lock lock(m_inbox.mutex);
            m_inbox.clock.start(monotonicUs());
        }
        m_began = true;
        if (m_options.hasPicture()) {
            const auto [width, height] = m_encoder.pictureSize();
            std::printf("recording %dx%d\n", width, height);
        } else {
            std::printf("recording\n");
        }
        std::fflush(stdout);
        return !m_options.hasPicture() || write(0);
    }

    // How long the recording is now, after following the pause signals.
    std::int64_t length() {
        const std::scoped_lock lock(m_inbox.mutex);
        const std::int64_t now = monotonicUs();
        if (pauseRequested) {
            m_inbox.clock.pause(now);
        } else {
            m_inbox.clock.resume(now);
        }
        return m_inbox.clock.length(now);
    }

    bool step(std::optional<std::int64_t> made) {
        const std::int64_t now = length();
        if (pauseRequested) {
            return true;
        }
        if (m_options.hideable && !m_hidden) {
            m_earlier.keep(now, m_canvas.picture());
        }
        // Pictures go in when they are due: at most `fps` a second. One that came too early
        // waits here, and goes in on time unless a newer one replaced it.
        const std::int64_t interval = kUsPerSecond / m_options.fps;
        const std::int64_t place = made.value_or(now - lag());
        if (m_options.hasPicture() &&
            ((m_dirty && place >= m_due - (interval / 4)) || place - m_lastPlace >= kRepeatUs)) {
            if (!write(place)) {
                return false;
            }
        }
        return writeSound(now - kSoundDelayUs);
    }

    bool write(std::int64_t place) {
        const std::int64_t interval = kUsPerSecond / m_options.fps;
        place = std::max(place, m_lastPlace + 1);
        m_due = place > m_due + interval ? place + interval : m_due + interval;
        m_lastPlace = place;
        m_dirty = false;
        m_canvas.cover();
        const bool ok = m_encoder.addPicture(m_canvas.picture(), place);
        m_canvas.uncover();
        return ok;
    }

    // Encodes the sound up to `until`.
    bool writeSound(std::int64_t until) {
        constexpr auto kBlock = static_cast<std::int64_t>(Encoder::kSoundBlock);
        const std::int64_t end = until * AudioMixer::kRate / kUsPerSecond;
        std::array<float, Encoder::kSoundBlock * AudioMixer::kChannels> block{};
        for (std::size_t track = 0; m_options.hasSound() && track < m_inbox.mixers.size();
             ++track) {
            while (true) {
                {
                    const std::scoped_lock lock(m_inbox.mutex);
                    AudioMixer& mixer = m_inbox.mixers.at(track);
                    if (mixer.taken() + kBlock > end) {
                        break;
                    }
                    mixer.take(block);
                }
                if (!m_encoder.addSound(track, block)) {
                    return false;
                }
            }
        }
        return true;
    }

    bool finish() {
        const std::int64_t end = length();
        // The last picture, at the end, gives the video its length.
        bool ok = !m_options.hasPicture() || write(end);
        constexpr std::int64_t kBlockUs =
            static_cast<std::int64_t>(Encoder::kSoundBlock) * kUsPerSecond / AudioMixer::kRate;
        ok = writeSound(end + kBlockUs) && ok;
        ok = m_encoder.finish() && ok;
        if (m_inbox.dropped > 0) {
            std::fprintf(stderr, "daylayer-recorder: dropped %llu frames\n",
                         static_cast<unsigned long long>(m_inbox.dropped));
        }
        return ok;
    }

    const Options& m_options;
    Inbox m_inbox;
    Canvas m_canvas;
    Streams m_streams; // After the inbox, which it writes to.
    Encoder m_encoder;
    std::string m_input;
    bool m_inputOpen = true;
    bool m_began = false;
    bool m_hidden = false;
    std::deque<Picture> m_lateScreens; // Not old enough yet; see kHideLagUs.
    std::deque<Picture> m_lateWebcam;
    std::optional<Picture> m_unseen; // The newest one that came while hidden.
    daylayer::core::Earlier<Picture> m_earlier;
    bool m_dirty = false; // The canvas has something that is not in the recording yet.
    std::int64_t m_due = 0;
    std::int64_t m_lastPlace = -1;
};

// Sends small webcam pictures to stdout, each as its width and height (32 bits each) and BGR0
// pixels, until a signal ends it or nobody reads them.
int preview(const Options& options) {
    Inbox inbox;
    Streams streams(options, inbox);
    if (!streams.start()) {
        return kFailed;
    }
    Converter converter;
    Picture small{.bytes = {}, .format = AV_PIX_FMT_BGR0};
    std::int64_t next = monotonicUs();
    while (true) {
        std::optional<Picture> picture;
        {
            std::unique_lock lock(inbox.mutex);
            inbox.ready.wait_for(lock, std::chrono::milliseconds(200),
                                 [&] { return !inbox.webcam.empty(); });
            if (inbox.hasFailed(Source::Webcam)) {
                return kNoWebcam;
            }
            if (!inbox.webcam.empty()) {
                picture = std::move(inbox.webcam.front());
                inbox.webcam.pop_front();
            }
        }
        if (!picture || monotonicUs() < next || picture->width <= 0) {
            continue;
        }
        next = monotonicUs() + kPreviewIntervalUs;
        small.width = std::min(kPreviewWidth, picture->width);
        small.height = std::max(1, picture->height * small.width / picture->width);
        if (!converter.convert(*picture, small)) {
            continue;
        }
        const std::array<std::int32_t, 2> size{small.width, small.height};
        std::fwrite(size.data(), sizeof(size), 1, stdout);
        std::fwrite(small.bytes.data(), 1, small.bytes.size(), stdout);
        if (std::fflush(stdout) != 0) {
            return 0;
        }
    }
}

// Says it on stdout, at once. False when nobody listens.
bool say(const std::string& line) {
    return std::puts(line.c_str()) >= 0 && std::fflush(stdout) == 0;
}

// Writes the picture like the file of a --layer. False on failure.
bool writePicture(const std::string& path, daylayer::core::ScrollStitcher& stitcher,
                  AVPixelFormat format) {
    const std::span<std::uint8_t> bytes = stitcher.bytes();
    for (std::size_t i = 0; i + 3 < bytes.size(); i += kBytesPerPixel) {
        if (format == AV_PIX_FMT_RGB0) {
            std::swap(bytes[i], bytes[i + 2]);
        }
        bytes[i + 3] = kMaxOpaque;
    }
    std::ofstream file(path, std::ios::binary);
    const std::array<std::int32_t, 2> size{stitcher.width(), stitcher.height()};
    file.write(reinterpret_cast<const char*>(size.data()), sizeof(size));
    file.write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
    file.close();
    return static_cast<bool>(file);
}

// The next picture of the screen. Waits for it a little; empty if none came.
std::optional<Picture> nextScreen(Inbox& inbox, bool& gone) {
    std::unique_lock lock(inbox.mutex);
    inbox.ready.wait_for(lock, std::chrono::milliseconds(50),
                         [&] { return !inbox.screens.empty(); });
    gone = inbox.hasFailed(Source::Screen);
    if (gone || inbox.screens.empty()) {
        return std::nullopt;
    }
    Picture picture = std::move(inbox.screens.front());
    inbox.screens.pop_front();
    return picture;
}

// Tells the app what a picture did.
void report(const daylayer::core::ScrollStitcher& stitcher,
            daylayer::core::ScrollStitcher::Result result, bool& lost) {
    using Result = daylayer::core::ScrollStitcher::Result;
    const bool nowLost = result == Result::Lost;
    if (nowLost != lost) {
        say(nowLost ? "lost" : "found");
    }
    lost = nowLost;
    if (result == Result::Grown || result == Result::Full) {
        say("size " + std::to_string(stitcher.width()) + ' ' + std::to_string(stitcher.height()));
    }
    if (result == Result::Full) {
        say("full");
    }
}

// Joins the screen's pictures into a tall one until a signal comes.
int scrollShot(const Options& options) {
    Inbox inbox;
    Streams streams(options, inbox);
    if (!streams.start()) {
        return kFailed;
    }
    daylayer::core::ScrollStitcher stitcher;
    AVPixelFormat format = AV_PIX_FMT_NONE;
    bool lost = false;
    const std::int64_t began = monotonicUs();
    std::int64_t stopBy = 0; // A page with a video on it never stops sending pictures.
    while (stopBy == 0 || monotonicUs() < stopBy) {
        if (stopRequested && stopBy == 0) {
            stopBy = monotonicUs() + kLastPicturesUs;
        }
        bool gone = false;
        const std::optional<Picture> picture = nextScreen(inbox, gone);
        if (gone) {
            break; // What is there is kept.
        }
        if (!picture) {
            if (stopBy != 0 ||
                (stitcher.height() == 0 && monotonicUs() - began > kStartTimeoutUs)) {
                break;
            }
            continue;
        }
        format = picture->format;
        const auto result = stitcher.add(picture->bytes, picture->width, picture->height);
        report(stitcher, result, lost);
    }
    streams.stop();
    if (stitcher.height() == 0) {
        return kFailed;
    }
    return writePicture(options.output, stitcher, format) ? 0 : kFailed;
}

} // namespace

int main(int argc, char* argv[]) {
    const std::span args(argv, static_cast<std::size_t>(argc));
    pw_init(&argc, &argv);
    if (args.size() == 2 && std::string_view(args[1]) == "--list-devices") {
        return Streams::listDevices();
    }
    const auto options = parseOptions(args);
    if (!options) {
        std::fputs(kUsage, stderr);
        return kBadUsage;
    }
    // Never goes on recording without Daylayer, which shows that it records.
    prctl(PR_SET_PDEATHSIG, SIGTERM);
    av_log_set_level(AV_LOG_ERROR); // FFmpeg reports encoder details at info level.
    if (options->preview) {
        return preview(*options); // A signal ends it at once: there is no file to finish.
    }
    struct sigaction action{};
    action.sa_handler = onSignal;
    for (const int signal : {SIGTERM, SIGINT, SIGUSR1, SIGUSR2}) {
        sigaction(signal, &action, nullptr);
    }
    const int status = options->scroll ? scrollShot(*options) : Recorder(*options).run();
    pw_deinit();
    return status;
}
