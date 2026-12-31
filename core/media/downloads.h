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

// One of several things on a page: a video of a playlist, a picture of a post or gallery.
struct DownloadItem {
    QString name{};
    QString kind{}; // "JPG", "1920 × 1080"; empty for a video.
    double seconds = 0;
    QUrl picture{};
    // Of a list inside the list, such as the videos and the shorts of a channel. Empty for all
    // others, which are asked for by their place.
    QUrl list{};
};

// What yt-dlp says about a page with a video, or gallery-dl about one with pictures.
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
    QList<DownloadItem> items; // Of a page with several things; the choices above are empty then.
};

// How to ask for a page.
struct DownloadPage {
    QUrl link;
    QString runtime;   // "node:/usr/bin/node", with which yt-dlp works out YouTube's addresses.
    QString browser;   // One of downloadBrowsers(), whose sign-in is used; empty for none.
    bool list = false; // All of the playlist that a video's address names as well.
};

// More than this many things of one page are not listed. Pictures take longer: some sites give
// a dozen at a time and want a pause in between.
constexpr int kMostItems = 500;
constexpr int kMostPictures = 100;
// The browsers whose cookies yt-dlp and gallery-dl can both read, by the name they know.
[[nodiscard]] const QStringList& downloadBrowsers();

// The web address in `text`; empty unless it is one with http or https.
[[nodiscard]] QUrl downloadLink(const QString& text);
// The arguments with which yt-dlp describes the page, for downloadInfo().
[[nodiscard]] QStringList downloadInfoArguments(const DownloadPage& page);
[[nodiscard]] QStringList runtimeArguments(const QString& runtime);
// Nothing if `browser` is not one of downloadBrowsers().
[[nodiscard]] QStringList browserArguments(const QString& browser);
// The same for gallery-dl and galleryInfo().
[[nodiscard]] QStringList galleryInfoArguments(const DownloadPage& page);
// Empty title and no choices if `json` is not from yt-dlp, or has nothing that can be saved.
[[nodiscard]] DownloadInfo downloadInfo(const QByteArray& json);
// The pictures and videos of a post or gallery, as items. No items if there are none.
[[nodiscard]] DownloadInfo galleryInfo(const QByteArray& json);
// {1, 2, 3, 7} as "1-3,7", for both programs; the places count from 1.
[[nodiscard]] QString itemRanges(QList<int> places);
[[nodiscard]] bool isItemRanges(const QString& ranges);
// Whether `format` is what downloadInfo() makes: ids joined by + and /, and nothing else.
[[nodiscard]] bool isDownloadFormat(const QString& format);

} // namespace daylayer::core
