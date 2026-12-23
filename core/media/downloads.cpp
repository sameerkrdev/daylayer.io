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

QStringList downloadInfoArguments(const QUrl& link, const QString& runtime) {
    return QStringList{u"--ignore-config"_s, u"--no-playlist"_s} + runtimeArguments(runtime) +
           QStringList{u"--playlist-items"_s,   u"1"_s,  u"--no-warnings"_s,
                       u"--dump-single-json"_s, u"--"_s, link.toString(QUrl::FullyEncoded)};
}

bool isDownloadFormat(const QString& format) {
    static const QRegularExpression ids(u"\\A[\\w.-]+(?:[+/][\\w.-]+)*\\z"_s);
    return !format.startsWith(u'-') && ids.match(format).hasMatch();
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one list after the other.
DownloadInfo downloadInfo(const QByteArray& json) {
    QJsonObject root = QJsonDocument::fromJson(json).object();
    // A post with several videos: the first one, as --no-playlist means.
    if (const QJsonArray entries = root.value(u"entries"_s).toArray(); !entries.isEmpty()) {
        root = entries.first().toObject();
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
                      .subtitles = !root.value(u"subtitles"_s).toObject().isEmpty()};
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
