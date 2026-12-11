// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <QString>
#include <QStringList>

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

// The FFmpeg command that makes a GIF of a video. Each picture gets its own colours: choosing
// them for the whole video would keep all of it in memory.
[[nodiscard]] inline QStringList gifCommand(const QString& video, const QString& gif) {
    return {QStringLiteral("ffmpeg"),
            QStringLiteral("-nostdin"),
            QStringLiteral("-n"),
            QStringLiteral("-loglevel"),
            QStringLiteral("error"),
            QStringLiteral("-i"),
            QStringLiteral("file:") + video,
            QStringLiteral("-vf"),
            QStringLiteral("fps=12,scale='min(960,iw)':-1:flags=lanczos,split[a][b];"
                           "[a]palettegen=stats_mode=single[p];[b][p]paletteuse=new=1"),
            QStringLiteral("file:") + gif};
}

} // namespace daylayer::app
