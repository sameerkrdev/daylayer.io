// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QString>
#include <QStringList>

namespace daylayer::app {

// "My year" as a picture to share (SYS-071): the title and a line for each number.
[[nodiscard]] QImage yearPicture(const QString& title, const QStringList& lines);

} // namespace daylayer::app
