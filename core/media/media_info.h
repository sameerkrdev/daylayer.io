// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QSize>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// What is known of a file before it is worked on.
struct MediaInfo {
    double seconds = 0;
    QSize size{};       // As it is shown: turned, if the camera was.
    bool video = false; // A moving one; a cover picture in a sound file is none.
    bool audio = false;
    int subtitles = 0;
    qint64 bytes = 0;
};

// The arguments for ffprobe, whose answer mediaInfo() reads.
[[nodiscard]] QStringList probeArguments(const QString& path);
[[nodiscard]] MediaInfo mediaInfo(const QByteArray& json);

} // namespace daylayer::core
