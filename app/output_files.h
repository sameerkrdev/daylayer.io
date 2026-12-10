// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <QString>

namespace daylayer::app {

// A new file name, "Daylayer <date> <time><suffix>", in `chosen`, or in `folder` under the
// standard `location` when nothing is chosen. Creates the folder.
[[nodiscard]] inline QString outputPath(const QString& chosen,
                                        QStandardPaths::StandardLocation location,
                                        const QString& folder, const QString& suffix) {
    const QDir dir(chosen.isEmpty() ? QStandardPaths::writableLocation(location) + u'/' + folder
                                    : chosen);
    dir.mkpath(QStringLiteral("."));
    return dir.filePath(
        QStringLiteral("Daylayer ") +
        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH-mm-ss")) + suffix);
}

} // namespace daylayer::app
