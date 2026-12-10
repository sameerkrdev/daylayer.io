// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QPainter>
#include <QVariantList>

namespace daylayer::app {

// Paints `values`, markup made with MarkupCanvas (app/qml/markup/) the way the canvas shows it. The
// mark format is described in markup_painter.cpp. `painter` maps the marks' coordinates to the
// target; scaleX and scaleY are that mapping's scale, which blur marks need to sample
// `pixelated`, a pixelated copy of the picture under the marks (see pixelate()).
void paintMarks(QPainter& painter, const QVariantList& values, const QImage& pixelated,
                qreal scaleX, qreal scaleY);

// `frame` in coarse blocks, at its own size, for blur marks.
[[nodiscard]] QImage pixelate(const QImage& frame);

} // namespace daylayer::app
