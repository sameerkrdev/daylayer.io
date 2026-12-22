// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/capture/crop.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

namespace daylayer::core {

// The free space around the pixel at x, y: from there to the left, right, up and down for as long
// as the colour stays that of the pixel, give or take `tolerance` in each channel (CAP-030).
// `pixels` has four bytes a pixel and `stride` bytes a row.
[[nodiscard]] inline PixelRect spaceAround(std::span<const std::uint8_t> pixels, std::size_t stride,
                                           int width, int height, int x, int y, int tolerance) {
    if (x < 0 || y < 0 || x >= width || y >= height) {
        return {};
    }
    const auto at = [stride](int column, int row) {
        return (static_cast<std::size_t>(row) * stride) + (static_cast<std::size_t>(column) * 4);
    };
    const std::size_t here = at(x, y);
    const auto same = [&](int column, int row) {
        const std::size_t there = at(column, row);
        if (there + 3 >= pixels.size() || here + 3 >= pixels.size()) {
            return false;
        }
        for (std::size_t channel = 0; channel < 3; ++channel) {
            if (std::abs(pixels[there + channel] - pixels[here + channel]) > tolerance) {
                return false;
            }
        }
        return true;
    };
    int left = x;
    int right = x;
    int top = y;
    int bottom = y;
    while (left > 0 && same(left - 1, y)) {
        --left;
    }
    while (right + 1 < width && same(right + 1, y)) {
        ++right;
    }
    while (top > 0 && same(x, top - 1)) {
        --top;
    }
    while (bottom + 1 < height && same(x, bottom + 1)) {
        ++bottom;
    }
    return {.x = left, .y = top, .width = right - left + 1, .height = bottom - top + 1};
}

} // namespace daylayer::core
