// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QString>
#include <QStringList>

namespace daylayer::app {

// "My year" as a picture to share (SYS-071): the title and a line for each number.
[[nodiscard]] QImage yearPicture(const QString& title, const QStringList& lines);
// One of its lines, large (CMD-152).
[[nodiscard]] QImage yearSlide(const QString& title, const QString& line, const QString& detail);

} // namespace daylayer::app
