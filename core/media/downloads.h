// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace daylayer::core {

// One thing to download from a page.
struct DownloadChoice {
    QString name;     // "1080p60", "129 kbps · English" or "1920 × 1080".
    QString kind;     // "MP4", "WebM", "M4A", "JPG".
    qint64 bytes = 0; // About; 0 if the site does not say.
    QString format;   // For yt-dlp's --format; empty for a picture.
    QUrl picture;
};

// What yt-dlp says about a page with a video.
struct DownloadInfo {
    QString title; // From the website, so never more than text.
    QString who;
    QString site;
    double seconds = 0;
    int height = 0; // Of the largest video.
    QUrl picture;
    QList<DownloadChoice> videos; // With sound.
    QList<DownloadChoice> silent;
    QList<DownloadChoice> sounds;
    QList<DownloadChoice> pictures;
    bool subtitles = false;
};

// The web address in `text`; empty unless it is one with http or https.
[[nodiscard]] QUrl downloadLink(const QString& text);
// The arguments with which yt-dlp describes the page, for downloadInfo().
[[nodiscard]] QStringList downloadInfoArguments(const QUrl& link, const QString& runtime = {});
// `runtime` is "node:/usr/bin/node", with which yt-dlp works out YouTube's addresses, or empty.
[[nodiscard]] QStringList runtimeArguments(const QString& runtime);
// Empty title and no choices if `json` is not from yt-dlp, or has nothing that can be saved.
[[nodiscard]] DownloadInfo downloadInfo(const QByteArray& json);
// Whether `format` is what downloadInfo() makes: ids joined by + and /, and nothing else.
[[nodiscard]] bool isDownloadFormat(const QString& format);

} // namespace daylayer::core
