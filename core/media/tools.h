// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/media/media_info.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <utility>

namespace daylayer::core {

// One of the media tools (MED, DWN): what it takes.
struct MediaTool {
    QString id;
    QString takes;      // "video", "sound" (a video too), "image", "pdf" or "link".
    bool joins = false; // All files make one; otherwise each file makes one.
};
[[nodiscard]] const QList<MediaTool>& mediaTools();

struct MediaFile {
    QString path;
    MediaInfo info;
};

// A program to run. No shell reads the arguments, and files are given as "file:..." or as full
// paths, so that no name is taken for an option.
struct MediaCommand {
    QString program;
    QStringList arguments;
    double seconds = 0; // How long the result is, for the progress; 0 if nobody knows.
    int count = 0;      // Of files it makes, for the progress; 0 for one, or if nobody knows.
    QString problem;    // Why there is no command: "time", "size", "sound", "subtitles" or "link".
};

// The ending of what the tool makes with these options, such as ".mp4".
[[nodiscard]] QString mediaEnding(const QString& tool, const QVariantMap& options,
                                  const QString& file);
// `target` is the file to make; for "download" and tools that make several files, it is the start
// of their names.
[[nodiscard]] MediaCommand mediaCommand(const QString& tool, const QList<MediaFile>& files,
                                        const QVariantMap& options, const QString& target);
// Seconds of "90", "1:30" or "0:01:30.5"; negative if it is none of these.
[[nodiscard]] double clockSeconds(const QString& text);

// Reads what FFmpeg says with "-progress": how many seconds are done, or a negative number.
[[nodiscard]] double progressSeconds(const QByteArray& line);
// The same for yt-dlp's lines, from 0 to 1.
[[nodiscard]] double downloadPart(const QByteArray& line);
// Which one of a list yt-dlp has come to, from 1, and of how many; 0 in all other lines.
[[nodiscard]] std::pair<int, int> downloadPlace(const QByteArray& line);

} // namespace daylayer::core
