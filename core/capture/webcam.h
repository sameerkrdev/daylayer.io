// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/capture/crop.h"

#include <algorithm>
#include <cmath>

namespace daylayer::core {

// How the webcam picture lies on a recording. `x` and `y` go from 0 (left, top) to 1 (right,
// bottom) inside a small margin. `width` and `height` are parts of the recording's width, both,
// so that its shape stays the same whatever the recording's size.
struct WebcamPlace {
    double x = 1;
    double y = 1;
    double width = 0.25;
    double height = 0.25 * 9 / 16;
    bool circle = false; // As wide as high: the smaller of the two.
};

// The margin around the webcam picture, in the units of the recording's size.
[[nodiscard]] inline int webcamMargin(int width, int height) {
    return static_cast<int>(std::lround(std::min(width, height) * 0.03));
}

// Where the webcam picture goes in a recording of width x height. Too large for the room, it is
// made smaller with the same shape.
[[nodiscard]] inline PixelRect webcamRect(int width, int height, const WebcamPlace& place) {
    const int margin = webcamMargin(width, height);
    const int roomX = width - (2 * margin);
    const int roomY = height - (2 * margin);
    if (roomX <= 0 || roomY <= 0) {
        return {};
    }
    double wide = std::max(1.0, width * place.width);
    double high = std::max(1.0, width * place.height);
    if (place.circle) {
        wide = high = std::min(wide, high);
    }
    const double fit = std::min({1.0, roomX / wide, roomY / high});
    const int w = std::clamp(static_cast<int>(std::lround(wide * fit)), 1, roomX);
    const int h = std::clamp(static_cast<int>(std::lround(high * fit)), 1, roomY);
    const auto at = [margin](double part, int room) {
        return margin + static_cast<int>(std::lround(std::clamp(part, 0.0, 1.0) * room));
    };
    return {.x = at(place.x, roomX - w), .y = at(place.y, roomY - h), .width = w, .height = h};
}

// A picture laid on a recording: its top left as parts of the recording's width and height, its
// width and height as parts of the recording's width. It may stick out.
struct LayerPlace {
    double x = 0;
    double y = 0;
    double width = 0;
    double height = 0;
};

[[nodiscard]] inline PixelRect layerRect(int width, int height, const LayerPlace& place) {
    return {.x = static_cast<int>(std::lround(place.x * width)),
            .y = static_cast<int>(std::lround(place.y * height)),
            .width = std::max(1, static_cast<int>(std::lround(place.width * width))),
            .height = std::max(1, static_cast<int>(std::lround(place.height * width)))};
}

// How much of pixel (x, y) is inside a rectangle of width x height with rounded corners: 0 to 1.
[[nodiscard]] inline double roundedCoverage(int x, int y, int width, int height, double radius) {
    const double dx = std::abs(x + 0.5 - (width / 2.0)) - ((width / 2.0) - radius);
    const double dy = std::abs(y + 0.5 - (height / 2.0)) - ((height / 2.0) - radius);
    const double outside = std::hypot(std::max(dx, 0.0), std::max(dy, 0.0));
    const double inside = std::min(std::max(dx, dy), 0.0);
    return std::clamp(0.5 - (outside + inside - radius), 0.0, 1.0);
}

} // namespace daylayer::core
