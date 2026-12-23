// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace daylayer::app {

// Both give a message for the user, empty if all went well. They take a while and may run FFmpeg,
// so not for the main thread. They never write over a file.

// Makes the picture `target`, whose ending says the format, from the one at `path`. Options:
// longest (side, 0 for as it is), turn (degrees), mirror, grey, behind ("white" or "black" under
// what is see-through), quality (1 to 100) and kilobytes (the most it may take).
[[nodiscard]] QString savePicture(const QString& path, const QVariantMap& options,
                                  const QString& target);
// Makes a PDF with one picture on each page.
[[nodiscard]] QString savePdf(const QStringList& paths, const QString& target);

} // namespace daylayer::app
