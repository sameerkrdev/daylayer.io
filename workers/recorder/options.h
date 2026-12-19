// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/capture/crop.h"
#include "core/capture/webcam.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace daylayer::recorder {

constexpr double kPlaceSteps = 1000; // --webcam-place counts X and Y in thousandths,
constexpr double kSizeSteps = 10000; // and sizes in 10000ths.

// What to record and how; see the usage text in main.cpp.
struct Options {
    // One shared monitor or window: its PipeWire node and its place on the desktop, in logical
    // pixels. A window has no known place, and an empty area.
    struct Screen {
        std::uint32_t node = 0;
        core::PixelRect area;
    };

    std::vector<Screen> screens;
    core::PixelRect crop;  // In the coordinates of the areas; empty for everything.
    bool hideable = false; // Its parent may hide the screens; see main.cpp.
    // Device names as --list-devices prints them, or "default"; empty for none.
    std::string webcam;
    std::string microphone;
    bool systemAudio = false;
    bool separateTracks = false; // Also the microphone and the computer's sound on their own.
    core::WebcamPlace webcamPlace;
    struct Layer {
        core::LayerPlace place;
        std::string file;
    };
    std::vector<Layer> layers;   // From the bottom up.
    std::size_t webcamLayer = 0; // How many layers lie under the webcam.
    bool webcamRounded = true;

    std::string output;
    std::string codec = "h264"; // Or hevc or av1.
    bool softwareOnly = false;
    int quality = 23; // The H.264 quantizer, for the other codecs too.
    int fps = 60;
    int maxHeight = 0; // Larger pictures are made smaller; 0 for no limit.

    bool preview = false; // Only send webcam pictures to stdout.
    bool scroll = false;  // One tall picture of a screen that scrolls, instead of a video.

    [[nodiscard]] bool hasSound() const { return systemAudio || !microphone.empty(); }
    // The mix and, with separate tracks, the microphone and the computer's sound.
    [[nodiscard]] std::size_t soundTracks() const {
        return separateTracks && systemAudio && !microphone.empty() ? 3 : 1;
    }
    [[nodiscard]] bool hasPicture() const { return !screens.empty() || !webcam.empty(); }
};

// Parses out.size() integers separated by `separator`, such as "0,0,640,360".
bool parseInts(std::string_view text, char separator, std::span<int> out);

[[nodiscard]] std::optional<Options> parseOptions(std::span<char*> args);

} // namespace daylayer::recorder
