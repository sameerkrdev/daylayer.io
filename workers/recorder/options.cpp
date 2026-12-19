// SPDX-License-Identifier: GPL-3.0-or-later
#include "options.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <string_view>
#include <system_error>
#include <utility>

namespace daylayer::recorder {

namespace {

constexpr int kMinQuality = 10;
constexpr int kMaxQuality = 40;
constexpr int kMaxFps = 240;
constexpr int kMinHeight = 144;

bool parseInt(std::string_view text, int low, int high, int& out) {
    return parseInts(text, ',', std::span(&out, 1)) && out >= low && out <= high;
}

bool parseScreen(std::string_view value, Options& options) {
    std::array<int, 5> numbers{};
    if (!parseInts(value, ',', numbers) || numbers[0] <= 0) {
        return false;
    }
    options.screens.push_back(
        {.node = static_cast<std::uint32_t>(numbers[0]),
         .area = {.x = numbers[1], .y = numbers[2], .width = numbers[3], .height = numbers[4]}});
    return true;
}

// Splits "1,2,3,4,rest" after `count` numbers; the rest may have commas.
bool splitNumbers(std::string_view value, std::span<int> numbers, std::string_view& rest) {
    std::size_t end = 0;
    for (std::size_t i = 0; i < numbers.size(); ++i) {
        end = value.find(',', end);
        if (end == std::string_view::npos) {
            return false;
        }
        ++end;
    }
    rest = value.substr(end);
    return parseInts(value.substr(0, end - 1), ',', numbers) && !rest.empty();
}

// --webcam-place X,Y,WIDTH,HEIGHT,SHAPE
bool parsePlace(std::string_view value, Options& options) {
    std::array<int, 4> numbers{};
    std::string_view shape;
    if (!splitNumbers(value, numbers, shape)) {
        return false;
    }
    options.webcamPlace = {.x = numbers[0] / kPlaceSteps,
                           .y = numbers[1] / kPlaceSteps,
                           .width = numbers[2] / kSizeSteps,
                           .height = numbers[3] / kSizeSteps,
                           .circle = shape == "circle"};
    options.webcamRounded = shape == "rounded";
    const auto valid = [](int size) { return size >= 1 && size <= kSizeSteps; };
    return valid(numbers[2]) && valid(numbers[3]) &&
           (shape == "circle" || shape == "rounded" || shape == "rectangle");
}

// --layer X,Y,WIDTH,HEIGHT,FILE
bool parseLayer(std::string_view value, Options& options) {
    std::array<int, 4> numbers{};
    std::string_view file;
    if (!splitNumbers(value, numbers, file) || numbers[2] < 1 || numbers[3] < 1) {
        return false;
    }
    options.layers.push_back({.place = {.x = numbers[0] / kSizeSteps,
                                        .y = numbers[1] / kSizeSteps,
                                        .width = numbers[2] / kSizeSteps,
                                        .height = numbers[3] / kSizeSteps},
                              .file = std::string(file)});
    return true;
}

bool parseOption(std::string_view key, std::string_view value, Options& options) {
    if (key == "--screen") {
        return parseScreen(value, options);
    }
    if (key == "--crop") {
        std::array<int, 4> crop{};
        const bool ok = parseInts(value, ',', crop);
        options.crop = {.x = crop[0], .y = crop[1], .width = crop[2], .height = crop[3]};
        return ok && !options.crop.isEmpty();
    }
    if (key == "--webcam" || key == "--preview") {
        options.webcam = value;
        options.preview = key == "--preview";
        return !value.empty();
    }
    if (key == "--webcam-place") {
        return parsePlace(value, options);
    }
    if (key == "--layer") {
        return parseLayer(value, options);
    }
    if (key == "--webcam-layer") {
        int count = 0;
        const bool ok = parseInt(value, 0, 1000, count);
        options.webcamLayer = static_cast<std::size_t>(count);
        return ok;
    }
    if (key == "--microphone") {
        options.microphone = value;
        return !value.empty();
    }
    if (key == "--system-audio") {
        options.systemAudio = value == "on";
        return value == "on" || value == "off";
    }
    if (key == "--separate-tracks") {
        options.separateTracks = value == "on";
        return value == "on" || value == "off";
    }
    if (key == "--hideable") {
        options.hideable = value == "on";
        return value == "on" || value == "off";
    }
    if (key == "--scroll") {
        options.scroll = value == "on";
        return value == "on" || value == "off";
    }
    if (key == "--output") {
        options.output = value;
        return !value.empty();
    }
    if (key == "--codec") {
        options.codec = value;
        return value == "h264" || value == "hevc" || value == "av1";
    }
    if (key == "--encoder") {
        options.softwareOnly = value == "software";
        return value == "auto" || value == "software";
    }
    if (key == "--quality") {
        return parseInt(value, kMinQuality, kMaxQuality, options.quality);
    }
    if (key == "--fps") {
        return parseInt(value, 1, kMaxFps, options.fps);
    }
    if (key == "--max-height") {
        return parseInt(value, kMinHeight, 1 << 14, options.maxHeight);
    }
    return false;
}

} // namespace

bool parseInts(std::string_view text, char separator, std::span<int> out) {
    for (std::size_t i = 0; i < out.size(); ++i) {
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out[i]);
        if (error != std::errc()) {
            return false;
        }
        text.remove_prefix(static_cast<std::size_t>(end - text.data()));
        const bool last = i + 1 == out.size();
        if (last != text.empty() || (!last && text.front() != separator)) {
            return false;
        }
        if (!last) {
            text.remove_prefix(1);
        }
    }
    return true;
}

std::optional<Options> parseOptions(std::span<char*> args) {
    Options options;
    if (args.size() % 2 == 0) {
        return std::nullopt; // Every option has a value.
    }
    for (std::size_t i = 1; i + 1 < args.size(); i += 2) {
        if (!parseOption(args[i], args[i + 1], options)) {
            return std::nullopt;
        }
    }
    if (options.preview) {
        return options;
    }
    // Windows have no place, so they cannot be cropped or lie among screens.
    const auto isWindow = [](const Options::Screen& screen) { return screen.area.isEmpty(); };
    const auto windows = std::ranges::count_if(options.screens, isWindow);
    if (windows > 0 &&
        (std::cmp_not_equal(windows, options.screens.size()) || !options.crop.isEmpty())) {
        return std::nullopt;
    }
    if (options.scroll && (options.screens.size() != 1 || windows > 0)) {
        return std::nullopt;
    }
    if (options.output.empty() || (!options.hasPicture() && !options.hasSound())) {
        return std::nullopt;
    }
    return options;
}

} // namespace daylayer::recorder
