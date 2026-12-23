// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QString>
#include <QVariantMap>

namespace daylayer::app {

// `picture` with other light and colours, as large as before. Values, each 0 for no change:
//   brightness, contrast, highlights, shadows, saturation, temperature, tint   -1 to 1
//   hue                      -180 to 180 degrees
//   black, white             what becomes black and white: 0 to 1, and 0 to -1 below full white
//   middle                   -1 to 1, darker or lighter between the two
//   sharpen, blur, vignette  0 to 1
[[nodiscard]] QImage adjusted(const QImage& picture, const QVariantMap& values);

// `picture` after one change, or a null picture if that is not possible. Places are in pixels.
//   "crop"        x, y, width, height
//   "turn"        degrees: 90, 180 or 270, to the right
//   "mirror", "flip"
//   "straighten"  degrees: -45 to 45; cut to what has no empty corners
//   "resize"      width, height
//   "clear"       x, y, tolerance (0 to 1), everywhere: the colour there becomes see-through,
//                 as far as it reaches, or in the whole picture
//   "cover"       x, y, width, height: filled from what is around it
[[nodiscard]] QImage edited(const QImage& picture, const QString& change,
                            const QVariantMap& options);

} // namespace daylayer::app
