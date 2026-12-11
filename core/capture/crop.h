// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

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

// `part` without see-through edges such as a window's shadow, judged by its middle row and
// column; all of it if those have nothing opaque. `pixels` has four bytes a pixel, alpha last.
[[nodiscard]] inline PixelRect opaquePart(std::span<const std::uint8_t> pixels, std::size_t stride,
                                          const PixelRect& part, bool even) {
    constexpr int kOpaque = 128;
    const auto opaque = [&](int x, int y) {
        const std::size_t at =
            (static_cast<std::size_t>(y) * stride) + (static_cast<std::size_t>(x) * 4) + 3;
        return at < pixels.size() && pixels[at] >= kOpaque;
    };
    const int row = part.y + (part.height / 2);
    const int column = part.x + (part.width / 2);
    int left = part.x;
    int right = part.x + part.width;
    int top = part.y;
    int bottom = part.y + part.height;
    while (left < right && !opaque(left, row)) {
        ++left;
    }
    while (right > left && !opaque(right - 1, row)) {
        --right;
    }
    while (top < bottom && !opaque(column, top)) {
        ++top;
    }
    while (bottom > top && !opaque(column, bottom - 1)) {
        --bottom;
    }
    PixelRect result{.x = left, .y = top, .width = right - left, .height = bottom - top};
    if (even) {
        result.width -= result.width % 2;
        result.height -= result.height % 2;
    }
    return result.isEmpty() ? part : result;
}

} // namespace daylayer::core
