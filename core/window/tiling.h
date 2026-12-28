// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPoint>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QString>

#include <optional>

namespace daylayer::core {

// Where the window command `what` (WRK-007, WRK-038 to WRK-041) puts a window whose frame is
// `frame`, on a screen whose free area is `area`. `gap` pixels go around tiled windows and between
// them (WRK-042). With `cycle`, a half that the window already fills becomes two thirds, then one
// third, then a half again (WRK-039). `edges` is the gap at the screen's edges; -1 for the same as
// `gap`. Empty for a name it does not know.
[[nodiscard]] std::optional<QRect> windowFrame(const QString& what, const QRect& frame,
                                               const QRect& area, int gap, bool cycle,
                                               int edges = -1);
// The part of the screen that a place always takes, from 0 to 1; empty for one that depends on the
// window.
[[nodiscard]] std::optional<QRectF> windowPart(const QString& what);
// Whether it is one of the four halves, which can change with every run.
[[nodiscard]] bool isHalf(const QString& what);

// The zone `part` of `area` (0 to 1), with gaps as above; tiling.js of the companion does the same.
[[nodiscard]] QRect zoneFrame(const QRectF& part, const QRect& area, int gap, int edges);

// The window at `size`, keeping its top left corner where it fits, inside `area` (WRK-040).
[[nodiscard]] QRect resizedFrame(const QRect& frame, const QRect& area, QSize size);
// The window with its top left corner at `to`, counted from the area's top left, inside it.
[[nodiscard]] QRect movedFrame(const QRect& frame, const QRect& area, QPoint to);

// Two whole numbers typed as "1280x720", "1280 × 720" or "100, 50"; empty for anything else.
[[nodiscard]] std::optional<QPoint> twoNumbers(const QString& text);

} // namespace daylayer::core
