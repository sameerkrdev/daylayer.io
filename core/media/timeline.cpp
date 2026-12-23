// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/media/timeline.h"

#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <numeric>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr double kShortest = 0.05;

QString number(double value) {
    return QString::number(value, 'f', 4);
}

double get(const QJsonObject& object, const char* key, double otherwise, double least,
           double most) {
    const double value = object.value(QLatin1StringView(key)).toDouble(otherwise);
    return std::isfinite(value) ? std::clamp(value, least, most) : otherwise;
}

QString tempo(double speed) {
    QString steps;
    while (speed < 0.5) {
        steps += u"atempo=0.5,"_s;
        speed /= 0.5;
    }
    while (speed > 2) {
        steps += u"atempo=2,"_s;
        speed /= 2;
    }
    return steps + u"atempo="_s + number(speed);
}

QString colorOf(const QJsonObject& object, const char* key, const QString& otherwise) {
    static const QRegularExpression color(u"^#[0-9a-fA-F]{6}$"_s);
    const QString wanted = object.value(QLatin1StringView(key)).toString();
    return color.match(wanted).hasMatch() ? wanted : otherwise;
}

struct ColorParts {
    int red = 0;
    int green = 0;
    int blue = 0;
};
ColorParts colorParts(const QString& color) { // Of "#rrggbb".
    const int all = color.sliced(1).toInt(nullptr, 16);
    return {.red = all >> 16, .green = (all >> 8) & 0xFF, .blue = all & 0xFF};
}

// A path inside a filter graph, where these characters mean something, twice over.
QString escaped(QString path) {
    static const QRegularExpression option(uR"(([\\':]))"_s);
    static const QRegularExpression graph(uR"(([\\'\[\],;]))"_s);
    path.replace(option, uR"(\\1)"_s);
    return path.replace(graph, uR"(\\1)"_s);
}

const QStringList& transitions() {
    static const QStringList list{
        u"fade"_s,       u"fadeblack"_s,   u"fadewhite"_s,  u"dissolve"_s,   u"wipeleft"_s,
        u"wiperight"_s,  u"slideleft"_s,   u"slideright"_s, u"slideup"_s,    u"slidedown"_s,
        u"circleopen"_s, u"zoomin"_s,      u"pixelize"_s,   u"wipeup"_s,     u"wipedown"_s,
        u"smoothleft"_s, u"smoothright"_s, u"smoothup"_s,   u"smoothdown"_s, u"circleclose"_s,
        u"radial"_s,     u"hblur"_s,       u"diagtl"_s,     u"hlslice"_s,    u"coverleft"_s,
        u"revealleft"_s, u"squeezeh"_s};
    return list;
}

// Ready mixes of colours.
const QHash<QString, QString>& looks() {
    static const QHash<QString, QString> list{
        {u"grey"_s, u"hue=s=0,"_s},
        {u"noir"_s, u"hue=s=0,eq=contrast=1.4:brightness=-0.04,"_s},
        {u"sepia"_s, u"colorchannelmixer=.393:.769:.189:0:.349:.686:.168:0:.272:.534:.131,"_s},
        {u"vivid"_s, u"eq=saturation=1.45:contrast=1.08,"_s},
        {u"faded"_s, u"curves=all='0/0.1 1/0.92',eq=saturation=0.8,"_s},
        {u"vintage"_s, u"curves=preset=vintage,"_s},
        {u"cinema"_s, u"colorbalance=rs=-0.12:bs=0.14:rh=0.12:bh=-0.12,eq=contrast=1.08,"_s},
        {u"night"_s, u"colorbalance=rm=-0.12:bm=0.18,eq=brightness=-0.1:saturation=0.75,"_s},
    };
    return list;
}

VideoClip clipOf(const QJsonObject& json) {
    constexpr double kDay = 86400;
    VideoClip clip;
    clip.file = json.value(u"file").toString();
    clip.image = json.value(u"image").toBool();
    clip.sound = json.value(u"sound").toBool() && !clip.image;
    clip.from = get(json, "from", 0, 0, kDay);
    clip.whole = get(json, "whole", 0, 0, kDay);
    clip.to = get(json, "to", 0, 0, clip.whole > 0 ? clip.whole : kDay);
    clip.speed = get(json, "speed", 1, 0.25, 4);
    clip.volume = get(json, "volume", 1, 0, 3);
    clip.brightness = get(json, "brightness", 0, -1, 1);
    clip.contrast = get(json, "contrast", 1, 0, 2);
    clip.saturation = get(json, "saturation", 1, 0, 3);
    clip.fill = json.value(u"fill").toBool();
    const QString transition = json.value(u"transition").toString();
    clip.transition = transitions().contains(transition) ? transition : QString();
    clip.transitionLength = get(json, "transitionLength", 0.5, 0.1, 3);
    const QString look = json.value(u"look").toString();
    clip.look = looks().contains(look) ? look : QString();
    clip.lut = json.value(u"lut").toString();
    clip.temperature = get(json, "temperature", 0, -1, 1);
    clip.vignette = get(json, "vignette", 0, 0, 1);
    clip.blur = get(json, "blur", 0, 0, 1);
    clip.sharpen = get(json, "sharpen", 0, 0, 1);
    constexpr double kMostCrop = 0.95; // Something has to be left.
    clip.cropLeft = get(json, "cropLeft", 0, 0, kMostCrop);
    clip.cropRight = get(json, "cropRight", 0, 0, kMostCrop - clip.cropLeft);
    clip.cropTop = get(json, "cropTop", 0, 0, kMostCrop);
    clip.cropBottom = get(json, "cropBottom", 0, 0, kMostCrop - clip.cropTop);
    clip.turn = static_cast<int>(get(json, "turn", 0, 0, 270)) / 90 * 90;
    clip.mirror = json.value(u"mirror").toBool();
    clip.flip = json.value(u"flip").toBool();
    clip.blurred = json.value(u"blurred").toBool();
    constexpr double kMostZoom = 8;
    clip.zoom = get(json, "zoom", 1, 1, kMostZoom);
    clip.zoomEnd = get(json, "zoomEnd", clip.zoom, 1, kMostZoom);
    clip.centerX = get(json, "centerX", 0.5, 0, 1);
    clip.centerY = get(json, "centerY", 0.5, 0, 1);
    clip.centerXEnd = get(json, "centerXEnd", clip.centerX, 0, 1);
    clip.centerYEnd = get(json, "centerYEnd", clip.centerY, 0, 1);
    clip.fadeIn = get(json, "fadeIn", 0, 0, 10);
    clip.fadeOut = get(json, "fadeOut", 0, 0, 10);
    clip.clear = json.value(u"clear").toBool();
    return clip;
}

double startOf(const VideoText& text) {
    return text.from;
}
double startOf(const auto& item) {
    return item.at;
}
double endOf(const VideoText& text) {
    return text.to;
}
double endOf(const VideoPicture& picture) {
    return picture.at + picture.length();
}
double endOf(const VideoMusic& music) {
    return music.at + music.to - music.from;
}

// Calls `run` with the list of that kind and the number of its tracks.
void withList(VideoProject& project, const QString& kind, const auto& run) {
    if (kind == u"texts") {
        run(project.texts, project.textTracks);
    } else if (kind == u"pictures") {
        run(project.pictures, project.pictureTracks);
    } else if (kind == u"music") {
        run(project.music, project.musicTracks);
    }
}

// The items by their tracks, the lowest first.
QList<qsizetype> byTrack(const auto& list) {
    QList<qsizetype> order(list.size());
    std::iota(order.begin(), order.end(), 0);
    std::ranges::stable_sort(order, {}, [&list](qsizetype index) { return list.at(index).track; });
    return order;
}

// What changes the colours of a clip; `height` is that of the whole video.
QString colorsGraph(const VideoClip& clip, int height) {
    QString graph;
    if (clip.brightness != 0 || clip.contrast != 1 || clip.saturation != 1) {
        graph += u"eq=brightness=%1:contrast=%2:saturation=%3,"_s.arg(
            number(clip.brightness), number(clip.contrast), number(clip.saturation));
    }
    if (clip.temperature != 0) {
        constexpr double kDaylight = 6500;
        graph += u"colortemperature=temperature=%1,"_s.arg(
            number(kDaylight - (clip.temperature * (clip.temperature > 0 ? 3500 : 5500))));
    }
    graph += looks().value(clip.look);
    if (!clip.lut.isEmpty() && QFileInfo(clip.lut).isFile()) {
        graph += u"lut3d=file=%1,"_s.arg(escaped(clip.lut));
    }
    if (clip.blur > 0) {
        graph += u"gblur=sigma=%1,"_s.arg(number(clip.blur * height / 20));
    }
    if (clip.sharpen > 0) {
        graph += u"unsharp=5:5:%1,"_s.arg(number(clip.sharpen * 2));
    }
    if (clip.vignette > 0) {
        graph += u"vignette=angle=%1,"_s.arg(number(clip.vignette));
    }
    return graph;
}

QString shapeGraph(const VideoClip& clip) {
    QString graph;
    const double width = 1 - clip.cropLeft - clip.cropRight;
    const double height = 1 - clip.cropTop - clip.cropBottom;
    if (width < 1 || height < 1) {
        graph += u"crop=iw*%1:ih*%2:iw*%3:ih*%4,"_s.arg(
            number(width), number(height), number(clip.cropLeft), number(clip.cropTop));
    }
    if (clip.turn == 90 || clip.turn == 270) {
        graph += clip.turn == 90 ? u"transpose=1,"_s : u"transpose=2,"_s;
    }
    // Half around is both.
    if (clip.mirror != (clip.turn == 180)) {
        graph += u"hflip,"_s;
    }
    if (clip.flip != (clip.turn == 180)) {
        graph += u"vflip,"_s;
    }
    return graph;
}

// The zoom, for frames that come `fps` times a second. FFmpeg's perspective filter moves by parts
// of a pixel; its zoompan shakes.
QString motionGraph(const VideoClip& clip, int fps) {
    if (clip.zoom == 1 && clip.zoomEnd == 1) {
        return {};
    }
    const auto between = [&](double from, double to) {
        const double frames = std::max(1.0, ((clip.cut + clip.length()) * fps) - 1);
        return u"(%1+(%2)*min(1,(on+%3)/%4))"_s.arg(number(from), number(to - from),
                                                    number(clip.cut * fps), number(frames));
    };
    const QString half = u"0.5/"_s + between(clip.zoom, clip.zoomEnd);
    const auto middle = [&half](const QString& wanted) { // So that no edge comes into view.
        return u"clip(%1,%2,1-%2)"_s.arg(wanted, half);
    };
    const QString x = middle(between(clip.centerX, clip.centerXEnd));
    const QString y = middle(between(clip.centerY, clip.centerYEnd));
    const QString left = u"'W*(%1-%2)'"_s.arg(x, half);
    const QString right = u"'W*(%1+%2)'"_s.arg(x, half);
    const QString top = u"'H*(%1-%2)'"_s.arg(y, half);
    const QString bottom = u"'H*(%1+%2)'"_s.arg(y, half);
    return u"perspective=x0=%1:y0=%3:x1=%2:y1=%3:x2=%1:y2=%4:x3=%2:y3=%4:eval=frame,"_s.arg(
        left, right, top, bottom);
}

// The fades of a clip whose times start at what was cut off: `name` is FFmpeg's filter.
QString fadeGraph(const VideoClip& clip, const QString& name, const QString& how = {}) {
    const double end = clip.cut + clip.length();
    QString graph;
    if (clip.fadeIn > 0) {
        graph += u"%1=t=in:st=0:d=%2%3,"_s.arg(name, number(std::min(clip.fadeIn, end)), how);
    }
    if (clip.fadeOut > 0) {
        const double length = std::min(clip.fadeOut, end);
        graph += u"%1=t=out:st=%2:d=%3%4,"_s.arg(name, number(end - length), number(length), how);
    }
    return graph;
}

QString soundGraph(const VideoClip& clip) {
    return u"asetpts=PTS-STARTPTS,"_s +
           (clip.clear ? u"highpass=f=80,afftdn=nr=12,dynaudnorm=f=250:g=15,"_s : QString()) +
           u"%1,volume=%2,"_s.arg(tempo(clip.speed), number(clip.volume));
}

// What FFmpeg reads for a clip.
QStringList clipInput(const VideoClip& clip, int fps) {
    const QString length = number(clip.to - clip.from);
    return clip.image ? QStringList{u"-loop"_s,           u"1"_s,  u"-framerate"_s,
                                    QString::number(fps), u"-t"_s, length}
                      : QStringList{u"-ss"_s, number(clip.from), u"-t"_s, length};
}

// One clip as [v<n>] and [a<n>], all alike, so that they can be joined.
QString clipGraph(const VideoClip& clip, qsizetype index, const VideoProject& project) {
    const QString size = u"%1:%2"_s.arg(project.size.width()).arg(project.size.height());
    const QString back = project.background.sliced(1);
    QString graph = u"[%1:v:0]setpts=(PTS-STARTPTS)/%2,"_s.arg(index).arg(number(clip.speed)) +
                    shapeGraph(clip);
    const QString cover = u"scale=%1:force_original_aspect_ratio=increase,crop=%1,"_s.arg(size);
    if (clip.fill) {
        graph += cover;
    } else if (clip.blurred) {
        graph += u"split[cb%1][cf%1];[cb%1]%2gblur=sigma=%3[cc%1];"
                 "[cf%1]scale=%4:force_original_aspect_ratio=decrease[cg%1];"
                 "[cc%1][cg%1]overlay=(W-w)/2:(H-h)/2,"_s.arg(index)
                     .arg(cover, number(project.size.height() / 25.0), size);
    } else {
        graph += u"scale=%1:force_original_aspect_ratio=decrease,pad=%1:-1:-1:color=0x%2,"_s.arg(
            size, back);
    }
    graph += colorsGraph(clip, project.size.height());
    // The last picture stays if the sound is a little longer.
    graph +=
        u"setsar=1,fps=%1,format=yuv420p,"_s.arg(project.fps) + motionGraph(clip, project.fps) +
        u"tpad=stop_mode=clone:stop_duration=1,trim=0:%1,settb=AVTB,"_s.arg(number(clip.length()));
    const QString late = u"PTS-STARTPTS+%1/TB,"_s.arg(number(clip.cut));
    if (const QString fades = fadeGraph(clip, u"fade"_s, u":color=0x"_s + back); !fades.isEmpty()) {
        graph += u"setpts="_s + late + fades;
    }
    graph += u"setpts=PTS-STARTPTS[v%1];"_s.arg(index);
    if (clip.sound) {
        graph += u"[%1:a:0]"_s.arg(index) + soundGraph(clip) +
                 u"aresample=48000,aformat=sample_fmts=fltp:channel_layouts=stereo,apad,"_s;
    } else {
        graph += u"anullsrc=r=48000:cl=stereo,aformat=sample_fmts=fltp:channel_layouts=stereo,"_s;
    }
    graph += u"atrim=0:%1,"_s.arg(number(clip.length()));
    if (const QString fades = clip.sound ? fadeGraph(clip, u"afade"_s) : QString();
        !fades.isEmpty()) {
        graph += u"asetpts="_s + late + fades;
    }
    return graph + u"asetpts=PTS-STARTPTS[a%1];"_s.arg(index);
}

} // namespace

double VideoProject::transitionAfter(qsizetype index) const {
    if (index < 0 || index + 1 >= clips.size() || clips.at(index).transition.isEmpty()) {
        return 0;
    }
    const double most = std::min(clips.at(index).length(), clips.at(index + 1).length()) / 2;
    return std::min(clips.at(index).transitionLength, most);
}

double VideoProject::start(qsizetype index) const {
    double at = 0;
    for (qsizetype i = 0; i < index; ++i) {
        at += clips.at(i).length() - transitionAfter(i);
    }
    return at;
}

double VideoProject::length() const {
    return clips.isEmpty() ? 0 : start(clips.size() - 1) + clips.constLast().length();
}

qsizetype VideoProject::clipPlace(double at) const {
    qsizetype place = 0;
    while (place < clips.size() && start(place) + (clips.at(place).length() / 2) < at) {
        ++place;
    }
    return place;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one value after the other.
VideoProject videoProject(const QJsonObject& json) {
    constexpr double kDay = 86400;
    constexpr int kTracks = 50;
    VideoProject project;
    project.size = {static_cast<int>(get(json, "width", 1920, 16, 7680)) / 2 * 2,
                    static_cast<int>(get(json, "height", 1080, 16, 7680)) / 2 * 2};
    project.fps = static_cast<int>(get(json, "fps", 30, 1, 120));
    project.background = colorOf(json, "background", project.background);
    const auto each = [&json](const char* key, const auto& add) {
        const QJsonArray list = json.value(QLatin1StringView(key)).toArray();
        for (const QJsonValue value : list) {
            add(value.toObject());
        }
    };
    const auto count = [&json](const char* key) {
        return static_cast<int>(get(json, key, 1, 1, kTracks));
    };
    project.textTracks = count("textTracks");
    project.pictureTracks = count("pictureTracks");
    project.musicTracks = count("musicTracks");
    // Older projects do not say on which track something is.
    const auto put = [&project](const QJsonObject& object, const QString& kind, auto& list,
                                auto item) {
        item.track = static_cast<int>(get(object, "track", 0, 0, kTracks - 1));
        list << item;
        if (!object.contains(u"track")) {
            settle(project, kind, list.size() - 1);
        }
    };
    each("clips", [&project](const QJsonObject& object) {
        const VideoClip clip = clipOf(object);
        if (!clip.file.isEmpty() && clip.length() >= kShortest) {
            project.clips << clip;
        }
    });
    each("texts", [&project, &put](const QJsonObject& object) {
        VideoText text{.text = object.value(u"text").toString(),
                       .from = get(object, "from", 0, 0, kDay),
                       .to = get(object, "to", 0, 0, kDay),
                       .x = get(object, "x", 0.5, 0, 1),
                       .y = get(object, "y", 0.85, 0, 1),
                       .size = get(object, "size", 0.07, 0.01, 0.5),
                       .box = object.value(u"box").toBool()};
        text.color = colorOf(object, "color", text.color);
        // Nothing that means more than a name to Fontconfig.
        static const QRegularExpression family(uR"(^[\p{L}\p{N} ._]{1,80}$)"_s);
        if (const QString font = object.value(u"font").toString(); family.match(font).hasMatch()) {
            text.font = font;
        }
        text.bold = object.value(u"bold").toBool();
        text.outline = object.value(u"outline").toBool();
        text.shadow = object.value(u"shadow").toBool();
        static const QStringList animations{u"fade"_s, u"rise"_s, u"slide"_s};
        const QString animation = object.value(u"animation").toString();
        text.animation = animations.contains(animation) ? animation : QString();
        if (text.to > text.from) {
            put(object, u"texts"_s, project.texts, text);
        }
    });
    each("pictures", [&project, &put](const QJsonObject& object) {
        VideoPicture picture{clipOf(object)};
        picture.transition.clear();
        if (object.contains(u"at")) {
            picture.at = get(object, "at", 0, 0, kDay);
        } else { // An older project, with pictures only and their times in the video.
            picture.image = true;
            picture.at = std::exchange(picture.from, 0);
            picture.to -= picture.at;
        }
        picture.x = get(object, "x", 0.5, 0, 1);
        picture.y = get(object, "y", 0.5, 0, 1);
        picture.width = get(object, "width", 0.3, 0.02, 1);
        picture.opacity = get(object, "opacity", 1, 0, 1);
        picture.key = colorOf(object, "key", {});
        picture.keyAmount = get(object, "keyAmount", 0.3, 0, 1);
        if (!picture.file.isEmpty() && picture.length() >= kShortest) {
            put(object, u"pictures"_s, project.pictures, picture);
        }
    });
    each("music", [&project, &put](const QJsonObject& object) {
        const double whole = get(object, "whole", 0, 0, kDay);
        VideoMusic music{.file = object.value(u"file").toString(),
                         .at = get(object, "at", 0, 0, kDay),
                         .from = get(object, "from", 0, 0, kDay),
                         .to = get(object, "to", 0, 0, whole > 0 ? whole : kDay),
                         .whole = whole,
                         .volume = get(object, "volume", 0.5, 0, 3),
                         .fade = get(object, "fade", 0, 0, 10)};
        music.duck = object.value(u"duck").toBool();
        if (!music.file.isEmpty() && music.to - music.from >= kShortest) {
            put(object, u"music"_s, project.music, music);
        }
    });
    const QJsonArray markers = json.value(u"markers").toArray();
    for (const QJsonValue marker : markers) {
        if (const double at = marker.toDouble(-1); at >= 0 && at <= kDay) {
            project.markers << at;
        }
    }
    std::ranges::sort(project.markers);
    for (const auto& kind : {u"texts"_s, u"pictures"_s, u"music"_s}) {
        withList(project, kind, [](const auto& list, int& tracks) {
            for (const auto& item : list) {
                tracks = std::max(tracks, item.track + 1);
            }
        });
    }
    return project;
}

namespace {

QJsonObject clipJson(const VideoClip& clip) {
    return {{u"file"_s, clip.file},
            {u"image"_s, clip.image},
            {u"sound"_s, clip.sound},
            {u"from"_s, clip.from},
            {u"to"_s, clip.to},
            {u"whole"_s, clip.whole},
            {u"speed"_s, clip.speed},
            {u"volume"_s, clip.volume},
            {u"brightness"_s, clip.brightness},
            {u"contrast"_s, clip.contrast},
            {u"saturation"_s, clip.saturation},
            {u"fill"_s, clip.fill},
            {u"transition"_s, clip.transition},
            {u"transitionLength"_s, clip.transitionLength},
            {u"look"_s, clip.look},
            {u"lut"_s, clip.lut},
            {u"temperature"_s, clip.temperature},
            {u"vignette"_s, clip.vignette},
            {u"blur"_s, clip.blur},
            {u"sharpen"_s, clip.sharpen},
            {u"cropLeft"_s, clip.cropLeft},
            {u"cropRight"_s, clip.cropRight},
            {u"cropTop"_s, clip.cropTop},
            {u"cropBottom"_s, clip.cropBottom},
            {u"turn"_s, clip.turn},
            {u"mirror"_s, clip.mirror},
            {u"flip"_s, clip.flip},
            {u"blurred"_s, clip.blurred},
            {u"zoom"_s, clip.zoom},
            {u"zoomEnd"_s, clip.zoomEnd},
            {u"centerX"_s, clip.centerX},
            {u"centerY"_s, clip.centerY},
            {u"centerXEnd"_s, clip.centerXEnd},
            {u"centerYEnd"_s, clip.centerYEnd},
            {u"fadeIn"_s, clip.fadeIn},
            {u"fadeOut"_s, clip.fadeOut},
            {u"clear"_s, clip.clear}};
}

} // namespace

QJsonObject projectJson(const VideoProject& project) {
    QJsonArray clips;
    for (const VideoClip& clip : project.clips) {
        clips << clipJson(clip);
    }
    QJsonArray texts;
    for (const VideoText& text : project.texts) {
        texts << QJsonObject{{u"text"_s, text.text},     {u"from"_s, text.from},
                             {u"to"_s, text.to},         {u"x"_s, text.x},
                             {u"y"_s, text.y},           {u"size"_s, text.size},
                             {u"color"_s, text.color},   {u"box"_s, text.box},
                             {u"track"_s, text.track},   {u"font"_s, text.font},
                             {u"bold"_s, text.bold},     {u"outline"_s, text.outline},
                             {u"shadow"_s, text.shadow}, {u"animation"_s, text.animation}};
    }
    QJsonArray pictures;
    for (const VideoPicture& picture : project.pictures) {
        QJsonObject object = clipJson(picture);
        object.insert(u"at"_s, picture.at);
        object.insert(u"x"_s, picture.x);
        object.insert(u"y"_s, picture.y);
        object.insert(u"width"_s, picture.width);
        object.insert(u"track"_s, picture.track);
        object.insert(u"opacity"_s, picture.opacity);
        object.insert(u"key"_s, picture.key);
        object.insert(u"keyAmount"_s, picture.keyAmount);
        pictures << object;
    }
    QJsonArray music;
    for (const VideoMusic& piece : project.music) {
        music << QJsonObject{
            {u"file"_s, piece.file}, {u"at"_s, piece.at},       {u"from"_s, piece.from},
            {u"to"_s, piece.to},     {u"whole"_s, piece.whole}, {u"volume"_s, piece.volume},
            {u"fade"_s, piece.fade}, {u"track"_s, piece.track}, {u"duck"_s, piece.duck}};
    }
    QJsonArray markers;
    for (const double marker : project.markers) {
        markers << marker;
    }
    return {{u"width"_s, project.size.width()},
            {u"height"_s, project.size.height()},
            {u"fps"_s, project.fps},
            {u"background"_s, project.background},
            {u"clips"_s, clips},
            {u"texts"_s, texts},
            {u"pictures"_s, pictures},
            {u"music"_s, music},
            {u"markers"_s, markers},
            {u"textTracks"_s, project.textTracks},
            {u"pictureTracks"_s, project.pictureTracks},
            {u"musicTracks"_s, project.musicTracks}};
}

namespace {

// What goes on over the whole clip goes on over both halves of it.
void shareMotion(VideoClip& first, VideoClip& second) {
    const double part = first.length() / (first.length() + second.length());
    const auto halve = [part](double from, double& firstEnd, double& secondStart) {
        firstEnd = secondStart = from + ((firstEnd - from) * part);
    };
    halve(first.zoom, first.zoomEnd, second.zoom);
    halve(first.centerX, first.centerXEnd, second.centerX);
    halve(first.centerY, first.centerYEnd, second.centerY);
    first.fadeOut = 0;
    second.fadeIn = 0;
}

} // namespace

qsizetype clipAt(const VideoProject& project, double at) {
    qsizetype index = project.clips.size() - 1;
    while (index >= 0 && at < project.start(index)) {
        --index;
    }
    return index;
}

bool splitClip(VideoProject& project, double at) {
    const qsizetype index = clipAt(project, at);
    if (index < 0) {
        return false;
    }
    VideoClip first = project.clips.at(index);
    VideoClip second = first;
    first.to = first.from + ((at - project.start(index)) * first.speed);
    first.transition.clear();
    second.from = first.to;
    if (first.length() < kShortest || second.length() < kShortest) {
        return false;
    }
    shareMotion(first, second);
    project.clips[index] = first;
    project.clips.insert(index + 1, second);
    return true;
}

void freezeClip(VideoProject& project, double at, const QString& still, double seconds) {
    const qsizetype index = clipAt(project, at);
    if (index < 0) {
        return;
    }
    // Near an end nothing is split, and the picture goes beside the clip.
    const bool early = at - project.start(index) < project.clips.at(index).length() / 2;
    const bool split = splitClip(project, at);
    const qsizetype place = split || !early ? index + 1 : index;
    VideoClip clip = project.clips.at(split ? index + 1 : index);
    clip.file = still;
    clip.image = true;
    clip.sound = false;
    clip.from = 0;
    clip.to = seconds;
    clip.whole = 0;
    clip.speed = 1;
    clip.fadeIn = clip.fadeOut = 0;
    clip.zoomEnd = clip.zoom;
    clip.centerXEnd = clip.centerX;
    clip.centerYEnd = clip.centerY;
    clip.transition.clear();
    project.clips.insert(place, clip);
}

bool splitItem(VideoProject& project, const QString& kind, qsizetype index, double at) {
    bool done = false;
    withList(project, kind, [&](auto& list, int& /*tracks*/) {
        if (index < 0 || index >= list.size() || at - startOf(list.at(index)) < kShortest ||
            endOf(list.at(index)) - at < kShortest) {
            return;
        }
        auto first = list.at(index);
        auto second = first;
        if constexpr (requires { first.at; }) {
            const double speed = [&first] {
                if constexpr (requires { first.speed; }) {
                    return first.speed;
                } else {
                    return 1.0;
                }
            }();
            first.to = first.from + ((at - first.at) * speed);
            second.from = first.to;
            second.at = at;
        } else {
            first.to = at;
            second.from = at;
        }
        if constexpr (requires { shareMotion(first, second); }) {
            shareMotion(first, second);
        }
        list[index] = first;
        list.insert(index + 1, second);
        done = true;
    });
    return done;
}

void settle(VideoProject& project, const QString& kind, qsizetype index) {
    withList(project, kind, [index](auto& list, int& tracks) {
        if (index < 0 || index >= list.size()) {
            return;
        }
        constexpr double kTouching = 0.001;
        auto& item = list[index];
        const auto covers = [&](const auto& other) {
            return &other != &item && other.track == item.track &&
                   startOf(other) < endOf(item) - kTouching &&
                   startOf(item) < endOf(other) - kTouching;
        };
        while (std::ranges::any_of(std::as_const(list), covers)) {
            ++item.track;
        }
        tracks = std::max(tracks, item.track + 1);
    });
}

void removeTrack(VideoProject& project, const QString& kind, int track) {
    withList(project, kind, [track](auto& list, int& tracks) {
        if (track < 0 || track >= tracks) {
            return;
        }
        list.removeIf([track](const auto& item) { return item.track == track; });
        for (auto& item : list) {
            item.track -= item.track > track ? 1 : 0;
        }
        tracks = std::max(1, tracks - 1);
    });
}

void liftClip(VideoProject& project, qsizetype index, double at, int track) {
    if (index < 0 || index >= project.clips.size()) {
        return;
    }
    VideoPicture picture{project.clips.takeAt(index)};
    picture.transition.clear();
    picture.at = std::max(0.0, at);
    picture.width = 0.5;
    picture.track = std::max(0, track);
    project.pictures << picture;
    settle(project, u"pictures"_s, project.pictures.size() - 1);
}

void lowerPicture(VideoProject& project, qsizetype index, qsizetype place) {
    if (index < 0 || index >= project.pictures.size()) {
        return;
    }
    const VideoPicture picture = project.pictures.takeAt(index);
    const auto& clip = static_cast<const VideoClip&>(picture); // Without its place over the video.
    project.clips.insert(std::clamp(place, qsizetype{0}, project.clips.size()), clip);
}

QByteArray soundPeaks(const QByteArray& samples, qsizetype each) {
    QList<qint16> all(samples.size() / qsizetype{sizeof(qint16)});
    std::memcpy(all.data(), samples.constData(), static_cast<size_t>(all.size()) * sizeof(qint16));
    QByteArray peaks;
    peaks.reserve((all.size() / each) + 1);
    for (qsizetype at = 0; at < all.size(); at += each) {
        int most = 0;
        for (qsizetype i = at; i < std::min(at + each, all.size()); ++i) {
            most = std::max(most, std::abs(int{all.at(i)}));
        }
        peaks.append(static_cast<char>(std::min(most / 128, 255)));
    }
    return peaks;
}

QList<VideoText> subtitleTexts(const QString& file) {
    static const QRegularExpression times(
        uR"((?:(\d+):)?(\d+):(\d+)[,.](\d+)\s*-->\s*(?:(\d+):)?(\d+):(\d+)[,.](\d+))"_s);
    static const QRegularExpression tag(u"<[^>]*>"_s);
    QList<VideoText> texts;
    bool reading = false;
    const auto clock = [](const QRegularExpressionMatch& match, int first) {
        return (match.captured(first).toDouble() * 3600) +
               (match.captured(first + 1).toDouble() * 60) + match.captured(first + 2).toDouble() +
               (u"0."_s + match.captured(first + 3)).toDouble();
    };
    const QStringList lines = file.split(u'\n');
    for (const QString& raw : lines) {
        const QString line = raw.trimmed();
        if (const auto match = times.match(line); match.hasMatch()) {
            texts << VideoText{.text = {},
                               .from = clock(match, 1),
                               .to = clock(match, 5),
                               .size = 0.055,
                               .box = true};
            reading = true;
        } else if (line.isEmpty()) {
            reading = false;
        } else if (reading) {
            QString& text = texts.last().text;
            text += (text.isEmpty() ? QString() : u"\n"_s) + QString(line).remove(tag);
        }
    }
    texts.removeIf(
        [](const VideoText& text) { return text.text.isEmpty() || text.to <= text.from; });
    return texts;
}

VideoProject startingAt(const VideoProject& project, double at) {
    if (at <= 0 || project.clips.isEmpty()) {
        return project;
    }
    at = std::min(at, project.length() - (2 * kShortest));
    VideoProject rest = project;
    rest.clips.clear();
    for (qsizetype i = 0; i < project.clips.size(); ++i) {
        VideoClip clip = project.clips.at(i);
        const double start = project.start(i);
        if (start + clip.length() - at < kShortest) {
            continue;
        }
        // What is left of a transition that has begun already.
        clip.transitionLength = project.transitionAfter(i);
        if (at > start) {
            clip.transitionLength = std::min(clip.transitionLength, start + clip.length() - at);
            clip.from += (at - start) * clip.speed;
            clip.cut = at - start;
        }
        rest.clips << clip;
    }
    // The texts keep their places in the list, which their files follow.
    for (VideoText& text : rest.texts) {
        text.from -= at;
        text.to -= at;
    }
    for (VideoPicture& picture : rest.pictures) {
        picture.at -= at;
        if (picture.at < 0) {
            picture.from -= picture.at * picture.speed;
            picture.cut = -picture.at;
            picture.at = 0;
        }
    }
    rest.pictures.removeIf(
        [](const VideoPicture& picture) { return picture.length() < kShortest; });
    for (VideoMusic& music : rest.music) {
        music.at -= at;
        if (music.at < 0) {
            music.from -= music.at;
            music.cut = -music.at;
            music.at = 0;
        }
    }
    rest.music.removeIf([](const VideoMusic& music) { return music.to - music.from < kShortest; });
    return rest;
}

VideoProject onePictureAt(const VideoProject& project, double at) {
    VideoProject rest = startingAt(project, at);
    // The next clip is in it too while one goes over into the other.
    while (rest.clips.size() > 1 && rest.start(rest.clips.size() - 1) >= kShortest) {
        rest.clips.removeLast();
    }
    for (VideoClip& clip : rest.clips) {
        clip.sound = false;
    }
    rest.pictures.removeIf([](const VideoPicture& picture) { return picture.at >= kShortest; });
    for (VideoPicture& picture : rest.pictures) {
        picture.sound = false;
    }
    rest.music.clear();
    return rest;
}

namespace {

// A picture or video over the video as [p<name>], at its time; what is see-through stays so.
QString pictureGraph(const VideoPicture& picture, qsizetype input, qsizetype name,
                     const VideoProject& project) {
    QString graph = u"[%1:v:0]setpts=(PTS-STARTPTS)/%2+%3/TB,"_s.arg(input).arg(
                        number(picture.speed), number(picture.cut)) +
                    shapeGraph(picture);
    if (!picture.key.isEmpty()) {
        const ColorParts key = colorParts(picture.key);
        graph += u"chromakey=0x%1:%2:0.08,format=rgba,"_s.arg(
            picture.key.sliced(1), number(0.03 + (0.4 * picture.keyAmount)));
        // The light of the screen on what is in front of it.
        if (key.green > key.red && key.green > key.blue) {
            graph += u"despill=type=green,"_s;
        } else if (key.blue > key.red && key.blue > key.green) {
            graph += u"despill=type=blue,"_s;
        }
    }
    if (QString colors = colorsGraph(picture, project.size.height()); !colors.isEmpty()) {
        colors.chop(1);
        graph += u"format=rgba,split[pa%1][pb%1];[pb%1]alphaextract[pc%1];[pa%1]%2[pd%1];"
                 "[pd%1][pc%1]alphamerge,"_s.arg(name)
                     .arg(colors);
    }
    // An even height too, which the filters below need.
    graph += u"scale=%1:-2,"_s.arg(
        std::max(2, static_cast<int>(picture.width * project.size.width()) / 2 * 2));
    if (const QString motion = motionGraph(picture, project.fps); !motion.isEmpty()) {
        graph += u"fps=%1,format=yuva420p,"_s.arg(project.fps) + motion;
    }
    if (picture.opacity < 1) {
        graph += u"format=rgba,colorchannelmixer=aa=%1,"_s.arg(number(picture.opacity));
    }
    if (const QString fades = fadeGraph(picture, u"fade"_s, u":alpha=1"_s); !fades.isEmpty()) {
        graph += u"format=rgba,"_s + fades;
    }
    return graph + u"setpts=PTS+(%1)/TB[p%2];"_s.arg(number(picture.at - picture.cut)).arg(name);
}

QString textGraph(const VideoText& text, const QString& file, int height) {
    const int size = std::max(4, static_cast<int>(text.size * height));
    // From 0 to 1 when the text comes, and back when it goes.
    const double takes = std::min(0.4, (text.to - text.from) / 2);
    const QString here = u"clip(min((t-(%1))/%3,((%2)-t)/%3),0,1)"_s.arg(
        number(text.from), number(text.to), number(takes));
    QString x = u"w*%1-tw/2"_s.arg(number(text.x));
    QString y = u"h*%1-th/2"_s.arg(number(text.y));
    if (text.animation == u"rise") {
        y += u"+h*0.06*(1-%1)"_s.arg(here);
    } else if (text.animation == u"slide") {
        x += u"-w*0.15*(1-%1)"_s.arg(here);
    }
    const QString font =
        (text.font.isEmpty() ? u"Sans"_s : text.font) + (text.bold ? u":bold"_s : QString());
    QString graph = u"drawtext=textfile="_s + escaped(file) + u":expansion=none:font="_s +
                    escaped(font) + u":fontcolor=0x"_s + text.color.sliced(1) + u":fontsize="_s +
                    QString::number(size) + u":x='"_s + x + u"':y='"_s + y +
                    u"':enable='between(t,"_s + number(text.from) + u',' + number(text.to) +
                    u")'"_s;
    if (!text.animation.isEmpty()) {
        graph += u":alpha='"_s + here + u'\'';
    }
    if (text.box) {
        graph += u":box=1:boxcolor=0x000000@0.6:boxborderw=%1"_s.arg(std::max(2, size / 6));
    }
    if (text.outline) { // The other way round from the letters.
        const ColorParts color = colorParts(text.color);
        const bool dark = color.red + color.green + color.blue < 3 * 90;
        graph += u":borderw=%1:bordercolor=0x%2"_s.arg(std::max(1, size / 16))
                     .arg(dark ? u"ffffff"_s : u"000000"_s);
    }
    if (text.shadow) {
        graph += u":shadowx=%1:shadowy=%1:shadowcolor=0x000000@0.7"_s.arg(std::max(1, size / 14));
    }
    return graph;
}

} // namespace

QStringList videoGraph(const VideoProject& project, const QStringList& textFiles) {
    QStringList arguments;
    QString graph;
    const auto input = [&arguments](const QStringList& before, const QString& file) {
        arguments += before;
        arguments << u"-i"_s << u"file:"_s + file;
    };
    qsizetype inputs = 0;
    for (const VideoClip& clip : project.clips) {
        input(clipInput(clip, project.fps), clip.file);
        graph += clipGraph(clip, inputs++, project);
    }
    QString video = u"v0"_s;
    QString sound = u"a0"_s;
    for (qsizetype i = 1; i < project.clips.size(); ++i) {
        const double over = project.transitionAfter(i - 1);
        const QString next = QString::number(i);
        if (over >= kShortest) {
            graph += u"[%1][v%2]xfade=transition=%3:duration=%4:offset=%5[vj%2];"_s.arg(
                video, next, project.clips.at(i - 1).transition, number(over),
                number(project.start(i)));
            graph += u"[%1][a%2]acrossfade=d=%3[aj%2];"_s.arg(sound, next, number(over));
        } else {
            graph +=
                u"[%1][%2][v%3][a%3]concat=n=2:v=1:a=1[vc%3][aj%3];[vc%3]fps=%4,settb=AVTB[vj%3];"_s
                    .arg(video, sound, next)
                    .arg(project.fps);
        }
        video = u"vj"_s + next;
        sound = u"aj"_s + next;
    }
    QString more; // The sounds beside those of the clips.
    qsizetype sounds = 1;
    int ducks = 0;
    const auto mix = [&](const QString& chain, double at) {
        graph += chain + u"adelay=%1:all=1[m%2];"_s.arg(static_cast<qint64>(at * 1000)).arg(sounds);
        more += u"[m%1]"_s.arg(sounds++);
    };
    const QString alike = u"aresample=48000,aformat=sample_fmts=fltp:channel_layouts=stereo,"_s;
    for (const qsizetype i : byTrack(project.pictures)) {
        const VideoPicture& picture = project.pictures.at(i);
        input(clipInput(picture, project.fps), picture.file);
        const qsizetype from = inputs++;
        graph += pictureGraph(picture, from, i, project);
        graph +=
            u"[%1][p%2]overlay=x=W*%3-w/2:y=H*%4-h/2:eof_action=pass:enable='between(t,%5,%6)'[vp%2];"_s
                .arg(video)
                .arg(i)
                .arg(number(picture.x), number(picture.y), number(picture.at),
                     number(picture.at + picture.length()));
        video = u"vp%1"_s.arg(i);
        if (picture.sound) {
            QString chain = u"[%1:a:0]"_s.arg(from) + soundGraph(picture) + alike;
            if (const QString fades = fadeGraph(picture, u"afade"_s); !fades.isEmpty()) {
                chain += u"asetpts=PTS-STARTPTS+%1/TB,"_s.arg(number(picture.cut)) + fades +
                         u"asetpts=PTS-STARTPTS,"_s;
            }
            mix(chain, picture.at);
        }
    }
    for (const qsizetype i : byTrack(project.texts)) {
        const VideoText& text = project.texts.at(i);
        if (i >= textFiles.size() || text.text.trimmed().isEmpty()) {
            continue;
        }
        graph += u"[%1]"_s.arg(video) + textGraph(text, textFiles.at(i), project.size.height()) +
                 u"[vt%1];"_s.arg(i);
        video = u"vt%1"_s.arg(i);
    }
    for (const VideoMusic& music : project.music) {
        const double length = music.to - music.from;
        input({u"-ss"_s, number(music.from), u"-t"_s, number(length)}, music.file);
        const double end = music.cut + length;
        const double fade = std::min(music.fade, end / 2);
        QString chain = u"[%1:a:0]asetpts=PTS-STARTPTS+%2/TB,volume=%3,"_s.arg(inputs++).arg(
                            number(music.cut), number(music.volume)) +
                        alike;
        if (fade > 0) {
            chain +=
                u"afade=t=in:d=%1,afade=t=out:st=%2:d=%1,"_s.arg(number(fade), number(end - fade));
        }
        chain += u"asetpts=PTS-STARTPTS,"_s;
        if (music.duck) {
            // Where it plays in the video first, so that both are at the same place.
            graph +=
                chain +
                u"adelay=%1:all=1[md%2];"_s.arg(static_cast<qint64>(music.at * 1000)).arg(ducks);
            mix(u"[md%1][mk%1]sidechaincompress=threshold=0.02:ratio=8:attack=80:release=700,"_s
                    .arg(ducks++),
                0);
            continue;
        }
        mix(chain, music.at);
    }
    if (ducks > 0) { // What the clips say is heard, and makes each of these quieter.
        graph += u"[%1]asplit=%2[main]"_s.arg(sound).arg(ducks + 1);
        for (int i = 0; i < ducks; ++i) {
            graph += u"[mk%1]"_s.arg(i);
        }
        graph += u';';
        sound = u"main"_s;
    }
    graph += u"[%1]format=yuv420p[v];[%2]"_s.arg(video, sound);
    graph += sounds == 1
                 ? u"anull[a]"_s
                 : more + u"amix=inputs=%1:duration=first:normalize=0,alimiter=limit=0.95[a]"_s.arg(
                              sounds);
    return arguments << u"-filter_complex"_s << graph;
}

VideoExport videoExport(const QString& format, const QString& quality) {
    int level = quality == u"good" ? 2 : 1;
    if (quality == u"small") {
        level = 0;
    }
    const auto crf = [level](std::array<int, 3> levels) {
        return QStringList{u"-crf"_s, QString::number(levels.at(static_cast<size_t>(level)))};
    };
    const QStringList both{u"-map"_s, u"[v]"_s, u"-map"_s, u"[a]"_s};
    const QStringList aac{u"-c:a"_s, u"aac"_s,       u"-b:a"_s,
                          u"192k"_s, u"-movflags"_s, u"+faststart"_s};
    if (format == u"hevc") {
        return {.ending = u".mp4"_s,
                .graph = {},
                .arguments =
                    both +
                    QStringList{u"-c:v"_s, u"libx265"_s, u"-preset"_s, u"medium"_s, u"-tag:v"_s,
                                u"hvc1"_s, u"-x265-params"_s, u"log-level=error"_s} +
                    crf({31, 26, 21}) + aac};
    }
    if (format == u"av1") {
        return {.ending = u".mp4"_s,
                .graph = {},
                .arguments = both + QStringList{u"-c:v"_s, u"libsvtav1"_s, u"-preset"_s, u"7"_s} +
                             crf({42, 34, 26}) + aac};
    }
    if (format == u"webm") {
        return {.ending = u".webm"_s,
                .graph = {},
                .arguments = both +
                             QStringList{u"-c:v"_s, u"libvpx-vp9"_s, u"-b:v"_s, u"0"_s,
                                         u"-row-mt"_s, u"1"_s, u"-cpu-used"_s, u"3"_s} +
                             crf({40, 33, 26}) +
                             QStringList{u"-c:a"_s, u"libopus"_s, u"-b:a"_s, u"160k"_s}};
    }
    if (format == u"mov") { // For other editors.
        return {.ending = u".mov"_s,
                .graph = {},
                .arguments =
                    both + QStringList{u"-c:v"_s, u"prores_ks"_s, u"-profile:v"_s,
                                       QString::number(level + 1), u"-c:a"_s, u"pcm_s16le"_s}};
    }
    if (format == u"gif") {
        // Colours for each picture: for all of them FFmpeg had to keep the whole video in memory.
        return {.ending = u".gif"_s,
                .graph = u";[v]fps=%1,split[ga][gb];[ga]palettegen=stats_mode=single[gp];"
                         "[gb][gp]paletteuse=new=1[g];[a]anullsink"_s.arg(10 + (5 * level)),
                .arguments = {u"-map"_s, u"[g]"_s}};
    }
    if (format == u"mp3") {
        static const std::array<QString, 3> rates{u"128k"_s, u"192k"_s, u"320k"_s};
        return {.ending = u".mp3"_s,
                .graph = u";[v]nullsink"_s,
                .arguments = {u"-map"_s, u"[a]"_s, u"-c:a"_s, u"libmp3lame"_s, u"-b:a"_s,
                              rates.at(static_cast<size_t>(level))}};
    }
    return {.ending = u".mp4"_s,
            .graph = {},
            .arguments = both + QStringList{u"-c:v"_s, u"libx264"_s, u"-preset"_s, u"medium"_s} +
                         crf({29, 23, 18}) + aac};
}

VideoProject resized(VideoProject project, int height) {
    const int shorter = std::min(project.size.width(), project.size.height());
    if (height > 0 && height != shorter) {
        const auto even = [&](int side) {
            return std::max(2,
                            static_cast<int>(std::lround(1.0 * side * height / shorter / 2)) * 2);
        };
        project.size = {even(project.size.width()), even(project.size.height())};
    }
    return project;
}

} // namespace daylayer::core
