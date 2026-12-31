// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/media/downloads.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMap>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

struct Format {
    QString id;
    QString ending;
    QString language;
    int height = 0;
    int fps = 0;
    bool video = false;
    bool audio = false;
    bool stream = false; // In pieces; slower to get, and often without a size.
    bool wide = false;   // HDR, which looks grey where it is not known.
    double rate = 0;     // In kbit/s.
    qint64 bytes = 0;
    QString codec;
};

Format formatOf(const QJsonObject& json, double seconds) {
    const auto has = [&json](const QString& key) {
        const QString codec = json.value(key).toString();
        return !codec.isEmpty() && codec != u"none";
    };
    Format format{.id = json.value(u"format_id"_s).toString(),
                  .ending = json.value(u"ext"_s).toString(),
                  .language = json.value(u"language"_s).toString(),
                  .height = json.value(u"height"_s).toInt(),
                  .fps = static_cast<int>(std::lround(json.value(u"fps"_s).toDouble())),
                  .video = has(u"vcodec"_s),
                  .audio = has(u"acodec"_s),
                  .stream = json.value(u"protocol"_s).toString().contains(u"m3u8"),
                  .wide = json.value(u"dynamic_range"_s).toString(u"SDR"_s) != u"SDR",
                  .rate = json.value(u"tbr"_s).toDouble(),
                  .codec = json.value(u"vcodec"_s).toString()};
    // Sites that say nothing of codecs have one file with both.
    if (!json.contains(u"vcodec"_s) && !json.contains(u"acodec"_s)) {
        static const QSet<QString> sounds{u"mp3"_s, u"m4a"_s,  u"opus"_s, u"ogg"_s,
                                          u"wav"_s, u"flac"_s, u"aac"_s};
        static const QSet<QString> videos{u"mp4"_s, u"webm"_s, u"mkv"_s, u"mov"_s, u"flv"_s};
        format.audio = sounds.contains(format.ending) || videos.contains(format.ending);
        format.video = videos.contains(format.ending);
    }
    const QJsonValue exact = json.value(u"filesize"_s);
    const double bytes =
        exact.isDouble() ? exact.toDouble() : json.value(u"filesize_approx"_s).toDouble();
    constexpr double kBits = 125; // Bytes a second in a kbit/s.
    format.bytes = static_cast<qint64>(bytes > 0 ? bytes : format.rate * kBits * seconds);
    return format;
}

// Which of two of the same height is better to have: whole files, then what plays everywhere.
int worth(const Format& format) {
    int points = format.stream ? 0 : 8;
    points += format.wide ? 0 : 4;
    points += format.ending == u"mp4" ? 2 : 0;
    points += format.codec.startsWith(u"avc") ? 1 : 0;
    return points;
}

bool better(const Format& one, const Format& other) {
    return std::pair(worth(one), one.rate) > std::pair(worth(other), other.rate);
}

QString kindOf(const QString& ending) {
    return ending == u"webm" ? u"WebM"_s : ending.toUpper();
}

QList<DownloadChoice> picturesOf(const QJsonObject& json) {
    QMap<int, DownloadChoice> found; // By width, one of each.
    for (const QJsonValue value : json.value(u"thumbnails"_s).toArray()) {
        const QJsonObject picture = value.toObject();
        const int width = picture.value(u"width"_s).toInt();
        const int height = picture.value(u"height"_s).toInt();
        const QUrl url(picture.value(u"url"_s).toString());
        const QString ending = url.path().section(u'.', -1).toLower();
        if (width <= 0 || height <= 0 || url.scheme() != u"https") {
            continue;
        }
        QString kind = u"JPG"_s;
        if (ending == u"webp" || ending == u"png") {
            kind = ending == u"webp" ? u"WebP"_s : u"PNG"_s;
        }
        found.insert(width, {.name = u"%1 × %2"_s.arg(width).arg(height),
                             .kind = kind,
                             .format = {},
                             .picture = url});
    }
    QList<DownloadChoice> result = found.values();
    std::ranges::reverse(result);
    return result;
}

// A playlist, a channel or a post with several videos.
DownloadInfo listOf(const QJsonObject& root, const QJsonArray& entries) {
    DownloadInfo info;
    info.title = root.value(u"title"_s).toString();
    info.who = root.value(u"uploader"_s).toString();
    info.site = root.value(u"extractor_key"_s).toString().remove(u"Tab"_s);
    for (const QJsonValue value : entries) {
        const QJsonObject entry = value.toObject();
        DownloadItem item;
        item.name = entry.value(u"title"_s).toString();
        item.seconds = entry.value(u"duration"_s).toDouble();
        // The addresses have no ending, so picturesOf() would call each a JPG; only one is wanted.
        const QJsonArray pictures = entry.value(u"thumbnails"_s).toArray();
        item.picture =
            QUrl(pictures.isEmpty() ? entry.value(u"thumbnail"_s).toString()
                                    : pictures.last().toObject().value(u"url"_s).toString());
        if (entry.value(u"_type"_s).toString() == u"playlist") {
            item.list = QUrl(entry.value(u"webpage_url"_s).toString());
        }
        if (item.name.isEmpty()) { // Private, or the site does not say.
            item.name = entry.value(u"id"_s).toString();
        }
        info.items << item;
    }
    const auto shown = std::ranges::find_if(
        info.items, [](const DownloadItem& item) { return !item.picture.isEmpty(); });
    info.picture = shown == info.items.end() ? QUrl() : shown->picture;
    return info;
}

} // namespace

QUrl downloadLink(const QString& text) {
    const QUrl link(text.trimmed(), QUrl::StrictMode);
    const bool good = link.isValid() && !link.host().isEmpty() &&
                      (link.scheme() == u"https" || link.scheme() == u"http");
    return good ? link : QUrl();
}

QStringList runtimeArguments(const QString& runtime) {
    return runtime.isEmpty() ? QStringList() : QStringList{u"--js-runtimes"_s, runtime};
}

bool isDownloadFormat(const QString& format) {
    static const QRegularExpression ids(u"\\A[\\w.-]+(?:[+/][\\w.-]+)*\\z"_s);
    return !format.startsWith(u'-') && ids.match(format).hasMatch();
}

const QStringList& downloadBrowsers() {
    static const QStringList known{u"firefox"_s, u"chrome"_s,  u"chromium"_s, u"brave"_s,
                                   u"edge"_s,    u"vivaldi"_s, u"opera"_s};
    return known;
}

QStringList browserArguments(const QString& browser) {
    return downloadBrowsers().contains(browser) ? QStringList{u"--cookies-from-browser"_s, browser}
                                                : QStringList();
}

QStringList downloadInfoArguments(const DownloadPage& page) {
    return QStringList{u"--ignore-config"_s, page.list ? u"--yes-playlist"_s : u"--no-playlist"_s} +
           runtimeArguments(page.runtime) + browserArguments(page.browser) +
           QStringList{u"--flat-playlist"_s,
                       u"--playlist-items"_s,
                       u":%1"_s.arg(kMostItems),
                       u"--no-warnings"_s,
                       u"--dump-single-json"_s,
                       u"--"_s,
                       page.link.toString(QUrl::FullyEncoded)};
}

QStringList galleryInfoArguments(const DownloadPage& page) {
    return QStringList{u"--config-ignore"_s, u"--no-input"_s} + browserArguments(page.browser) +
           QStringList{u"--range"_s, u"1-%1"_s.arg(kMostPictures), u"--dump-json"_s, u"--"_s,
                       page.link.toString(QUrl::FullyEncoded)};
}

QString itemRanges(QList<int> places) {
    std::ranges::sort(places);
    QStringList parts;
    for (qsizetype i = 0; i < places.size();) {
        qsizetype end = i;
        while (end + 1 < places.size() && places.at(end + 1) <= places.at(end) + 1) {
            ++end;
        }
        parts << (places.at(end) == places.at(i)
                      ? QString::number(places.at(i))
                      : u"%1-%2"_s.arg(places.at(i)).arg(places.at(end)));
        i = end + 1;
    }
    return parts.join(u',');
}

bool isItemRanges(const QString& ranges) {
    static const QRegularExpression known(u"\\A\\d+(-\\d+)?(,\\d+(-\\d+)?)*\\z"_s);
    return known.match(ranges).hasMatch();
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one kind of entry after the other.
DownloadInfo galleryInfo(const QByteArray& json) {
    // Each is [what it is, ...]: 2 with facts about the page, 3 with an address and facts about
    // that file, 6 with the address of another page.
    constexpr int kPage = 2;
    constexpr int kFile = 3;
    constexpr int kOther = 6;
    DownloadInfo info;
    int pages = 0;
    const auto first = [](const QJsonObject& facts, std::initializer_list<QStringView> keys) {
        for (const QStringView key : keys) {
            if (const QString text = facts.value(key).toString().simplified(); !text.isEmpty()) {
                return text;
            }
        }
        return QString();
    };
    for (const QJsonValue value : QJsonDocument::fromJson(json).array()) {
        const QJsonArray entry = value.toArray();
        const int what = entry.at(0).toInt();
        const QJsonObject facts = entry.last().toObject();
        if (what == kPage) {
            const QString title =
                first(facts, {u"gallery", u"album", u"title", u"description", u"content"});
            const QString who =
                first(facts, {u"username", u"fullname", u"user", u"artist", u"author"});
            // Several posts have no title together.
            info.title = pages == 0 || info.title == title ? title : QString();
            info.who = pages == 0 || info.who == who ? who : QString();
            info.site = first(facts, {u"category"});
            ++pages;
        }
        const QUrl url(entry.at(1).toString());
        if (what == kOther && (url.scheme() == u"https" || url.scheme() == u"http")) {
            info.items << DownloadItem{.name = url.host() + url.path(), .list = url};
        } else if (what == kFile) {
            const QString ending = first(facts, {u"extension"}).toLower();
            const int width = facts.value(u"width"_s).toInt();
            const int height = facts.value(u"height"_s).toInt();
            QStringList kind{ending == u"jpeg" ? u"JPG"_s : kindOf(ending)};
            if (width > 0 && height > 0) {
                kind << u"%1 × %2"_s.arg(width).arg(height);
            }
            kind.removeAll(QString());
            static const QSet<QString> shown{u"jpg"_s, u"jpeg"_s, u"png"_s, u"webp"_s, u"gif"_s};
            const QString name = first(facts, {u"filename", u"title"});
            info.items << DownloadItem{
                .name = name.isEmpty() ? QString::number(info.items.size() + 1) : name,
                .kind = kind.join(u" · "_s),
                .picture = shown.contains(ending) ? url : QUrl()};
        }
    }
    if (!info.items.isEmpty()) {
        info.picture = info.items.constFirst().picture;
    }
    return info;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one list after the other.
DownloadInfo downloadInfo(const QByteArray& json) {
    QJsonObject root = QJsonDocument::fromJson(json).object();
    if (const QJsonArray entries = root.value(u"entries"_s).toArray();
        entries.size() == 1 && entries.first().toObject().contains(u"formats"_s)) {
        root = entries.first().toObject(); // A post with one video.
    } else if (!entries.isEmpty()) {
        return listOf(root, entries);
    }
    DownloadInfo info{.title = root.value(u"title"_s).toString(),
                      .who = root.value(u"uploader"_s).toString(),
                      .site = root.value(u"extractor_key"_s).toString(),
                      .seconds = root.value(u"duration"_s).toDouble(),
                      .picture = QUrl(root.value(u"thumbnail"_s).toString()),
                      .videos = {},
                      .silent = {},
                      .sounds = {},
                      .pictures = picturesOf(root),
                      .subtitles = !root.value(u"subtitles"_s).toObject().isEmpty(),
                      .items = {}};
    QMap<std::pair<int, bool>, Format> whole; // By height, and whether it is a fast one.
    QMap<std::pair<int, bool>, Format> silent;
    QList<Format> sounds;
    for (const QJsonValue value : root.value(u"formats"_s).toArray()) {
        const QJsonObject object = value.toObject();
        const Format format = formatOf(object, info.seconds);
        if (!isDownloadFormat(format.id) || object.value(u"has_drm"_s).toBool() ||
            (!format.video && !format.audio)) {
            continue;
        }
        if (!format.video) {
            // Louder and quieter evened out: the same sound twice.
            if (!format.id.endsWith(u"-drc")) {
                sounds << format;
            }
            continue;
        }
        auto& list = format.audio ? whole : silent;
        constexpr int kFast = 40;
        const std::pair key(format.height, format.fps > kFast);
        if (const auto other = list.constFind(key);
            other == list.cend() || better(format, *other)) {
            list.insert(key, format);
        }
    }
    std::ranges::stable_sort(
        sounds, [](const Format& one, const Format& other) { return one.rate > other.rate; });
    // For the videos, sound that fits into an MP4.
    auto beside = std::ranges::find_if(
        sounds, [](const Format& sound) { return sound.ending == u"m4a" && !sound.stream; });
    if (beside == sounds.end()) {
        beside = sounds.begin();
    }
    const auto name = [](const Format& format) {
        constexpr int kFast = 40;
        return format.height <= 0
                   ? format.id
                   : u"%1p%2"_s.arg(format.height)
                         .arg(format.fps > kFast ? QString::number(format.fps) : QString());
    };
    auto together = whole;
    for (auto it = silent.cbegin(); it != silent.cend(); ++it) {
        info.silent.prepend({.name = name(*it),
                             .kind = kindOf(it->ending),
                             .bytes = it->bytes,
                             .format = it->id,
                             .picture = {}});
        if (beside != sounds.end() && !whole.contains(it.key())) {
            Format both = *it;
            both.id += u'+' + beside->id;
            both.bytes = it->bytes > 0 ? it->bytes + beside->bytes : 0;
            both.ending = u"mp4"_s;
            together.insert(it.key(), both);
        }
    }
    for (const Format& format : std::as_const(together)) {
        info.height = std::max(info.height, format.height);
        info.videos.prepend({.name = name(format),
                             .kind = kindOf(format.ending),
                             .bytes = format.bytes,
                             .format = format.id,
                             .picture = {}});
    }
    if (info.videos.isEmpty() && !info.silent.isEmpty()) {
        info.height = silent.lastKey().first;
    }
    QSet<QString> seen;
    for (const Format& sound : std::as_const(sounds)) {
        QStringList parts;
        if (sound.rate > 0) {
            parts << u"%1 kbps"_s.arg(std::lround(sound.rate));
        }
        if (!sound.language.isEmpty()) {
            const QLocale::Language language = QLocale(sound.language).language();
            parts << (language == QLocale::C ? sound.language
                                             : QLocale::languageToString(language));
        }
        const QString called = parts.isEmpty() ? sound.id : parts.join(u" · "_s);
        if (seen.contains(called + sound.ending)) {
            continue;
        }
        seen.insert(called + sound.ending);
        info.sounds << DownloadChoice{.name = called,
                                      .kind = kindOf(sound.ending),
                                      .bytes = sound.bytes,
                                      .format = sound.id,
                                      .picture = {}};
    }
    return info;
}

} // namespace daylayer::core
