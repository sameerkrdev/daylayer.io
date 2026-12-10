// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/capture/crop.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace daylayer::core {

// A picture placed on a background (CAP-013 to CAP-016): the frame's size and where the picture
// sits in it, in the picture's own pixels.
struct FrameLayout {
    int width = 0;
    int height = 0;
    PixelRect picture;
};

// Pads the picture on every side by `paddingPercent` of its longer side, then, when ratioWidth
// and ratioHeight are both positive, grows the frame's shorter direction until the frame has that
// aspect ratio. The picture stays centred. A picture with no pixels gives an empty layout.
[[nodiscard]] inline FrameLayout layoutFrame(int pictureWidth, int pictureHeight,
                                             double paddingPercent, int ratioWidth,
                                             int ratioHeight) {
    if (pictureWidth <= 0 || pictureHeight <= 0) {
        return {};
    }
    const double percent = std::clamp(paddingPercent, 0.0, 100.0);
    const auto pad =
        static_cast<int>(std::lround(std::max(pictureWidth, pictureHeight) * percent / 100.0));
    int width = pictureWidth + (2 * pad);
    int height = pictureHeight + (2 * pad);
    if (ratioWidth > 0 && ratioHeight > 0) {
        const std::int64_t across = std::int64_t{width} * ratioHeight;
        const std::int64_t down = std::int64_t{height} * ratioWidth;
        if (across > down) {
            height = static_cast<int>((across + ratioWidth - 1) / ratioWidth);
        } else if (down > across) {
            width = static_cast<int>((down + ratioHeight - 1) / ratioHeight);
        }
    }
    return {.width = width,
            .height = height,
            .picture = {.x = (width - pictureWidth) / 2,
                        .y = (height - pictureHeight) / 2,
                        .width = pictureWidth,
                        .height = pictureHeight}};
}

} // namespace daylayer::core
