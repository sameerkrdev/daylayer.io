// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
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

// `folder`/`base`.`ending`, or with a number if that exists: nothing is written over.
[[nodiscard]] inline QString freePath(const QString& folder, const QString& base,
                                      const QString& ending) {
    QString path = folder + u'/' + base + ending;
    for (int number = 2; QFileInfo::exists(path); ++number) {
        path = QStringLiteral("%1/%2 %3%4").arg(folder, base).arg(number).arg(ending);
    }
    return path;
}

// The same place and name as `path`, with another ending.
[[nodiscard]] inline QString freePathBeside(const QString& path, const QString& ending) {
    const QFileInfo info(path);
    return freePath(info.path(), info.completeBaseName(), ending);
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
