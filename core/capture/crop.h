// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>

namespace daylayer::core {

struct PixelRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    [[nodiscard]] bool isEmpty() const { return width <= 0 || height <= 0; }
};

// Maps `logical`, in the coordinates of a source that is logicalWidth x logicalHeight logical
// pixels, onto a frame of that whole source that is frameWidth x frameHeight pixels. The result
// is clamped to the frame. With `even`, width and height are rounded down to even numbers, which
// 4:2:0 video encoders need. An empty result means no part of the rectangle is in the frame.
[[nodiscard]] inline PixelRect toFramePixels(const PixelRect& logical, int logicalWidth,
                                             int logicalHeight, int frameWidth, int frameHeight,
                                             bool even) {
    if (logicalWidth <= 0 || logicalHeight <= 0 || frameWidth <= 0 || frameHeight <= 0) {
        return {};
    }
    const double sx = static_cast<double>(frameWidth) / logicalWidth;
    const double sy = static_cast<double>(frameHeight) / logicalHeight;
    const auto scaled = [](int value, double scale, int low, int high) {
        return std::clamp(static_cast<int>(std::lround(value * scale)), low, high);
    };
    const int left = scaled(logical.x, sx, 0, frameWidth);
    const int top = scaled(logical.y, sy, 0, frameHeight);
    const int right = scaled(logical.x + logical.width, sx, left, frameWidth);
    const int bottom = scaled(logical.y + logical.height, sy, top, frameHeight);
    PixelRect result{.x = left, .y = top, .width = right - left, .height = bottom - top};
    if (even) {
        result.width -= result.width % 2;
        result.height -= result.height % 2;
    }
    return result.isEmpty() ? PixelRect{} : result;
}

} // namespace daylayer::core
