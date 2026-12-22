// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/media/timeline.h"

#include <QJsonArray>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>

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

// A path inside a filter graph, where these characters mean something, twice over.
QString escaped(QString path) {
    static const QRegularExpression option(uR"(([\\':]))"_s);
    static const QRegularExpression graph(uR"(([\\'\[\],;]))"_s);
    path.replace(option, uR"(\\1)"_s);
    return path.replace(graph, uR"(\\1)"_s);
}

const QStringList& transitions() {
    static const QStringList list{u"fade"_s,     u"fadeblack"_s, u"fadewhite"_s,  u"dissolve"_s,
                                  u"wipeleft"_s, u"wiperight"_s, u"slideleft"_s,  u"slideright"_s,
                                  u"slideup"_s,  u"slidedown"_s, u"circleopen"_s, u"zoomin"_s,
                                  u"pixelize"_s};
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
    return clip;
}

// One clip as [v<n>] and [a<n>], all alike, so that they can be joined.
QString clipGraph(const VideoClip& clip, qsizetype index, const VideoProject& project) {
    const QString width = QString::number(project.size.width());
    const QString height = QString::number(project.size.height());
    const QString size = width + u':' + height;
    QString graph = u"[%1:v:0]setpts=(PTS-STARTPTS)/%2,"_s.arg(index).arg(number(clip.speed));
    graph += clip.fill
                 ? u"scale=%1:force_original_aspect_ratio=increase,crop=%1,"_s.arg(size)
                 : u"scale=%1:force_original_aspect_ratio=decrease,pad=%1:-1:-1:color=0x%2,"_s.arg(
                       size, project.background.sliced(1));
    if (clip.brightness != 0 || clip.contrast != 1 || clip.saturation != 1) {
        graph += u"eq=brightness=%1:contrast=%2:saturation=%3,"_s.arg(
            number(clip.brightness), number(clip.contrast), number(clip.saturation));
    }
    // The last picture stays if the sound is a little longer.
    graph += u"setsar=1,fps=%1,format=yuv420p,tpad=stop_mode=clone:stop_duration=1,trim=0:%2,"
             "settb=AVTB,setpts=PTS-STARTPTS[v%3];"_s.arg(project.fps)
                 .arg(number(clip.length()))
                 .arg(index);
    if (clip.sound) {
        graph += u"[%1:a:0]asetpts=PTS-STARTPTS,%2,volume=%3,aresample=48000,"
                 "aformat=sample_fmts=fltp:channel_layouts=stereo,apad,"_s.arg(index)
                     .arg(tempo(clip.speed), number(clip.volume));
    } else {
        graph += u"anullsrc=r=48000:cl=stereo,aformat=sample_fmts=fltp:channel_layouts=stereo,"_s;
    }
    return graph + u"atrim=0:%1,asetpts=PTS-STARTPTS[a%2];"_s.arg(number(clip.length())).arg(index);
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

VideoProject videoProject(const QJsonObject& json) {
    constexpr double kDay = 86400;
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
    each("clips", [&project](const QJsonObject& object) {
        const VideoClip clip = clipOf(object);
        if (!clip.file.isEmpty() && clip.length() >= kShortest) {
            project.clips << clip;
        }
    });
    each("texts", [&project](const QJsonObject& object) {
        VideoText text{.text = object.value(u"text").toString(),
                       .from = get(object, "from", 0, 0, kDay),
                       .to = get(object, "to", 0, 0, kDay),
                       .x = get(object, "x", 0.5, 0, 1),
                       .y = get(object, "y", 0.85, 0, 1),
                       .size = get(object, "size", 0.07, 0.01, 0.5),
                       .box = object.value(u"box").toBool()};
        text.color = colorOf(object, "color", text.color);
        if (text.to > text.from) {
            project.texts << text;
        }
    });
    each("pictures", [&project](const QJsonObject& object) {
        const VideoPicture picture{.file = object.value(u"file").toString(),
                                   .from = get(object, "from", 0, 0, kDay),
                                   .to = get(object, "to", 0, 0, kDay),
                                   .x = get(object, "x", 0.5, 0, 1),
                                   .y = get(object, "y", 0.5, 0, 1),
                                   .width = get(object, "width", 0.3, 0.02, 1)};
        if (!picture.file.isEmpty() && picture.to > picture.from) {
            project.pictures << picture;
        }
    });
    each("music", [&project](const QJsonObject& object) {
        const double whole = get(object, "whole", 0, 0, kDay);
        const VideoMusic music{.file = object.value(u"file").toString(),
                               .at = get(object, "at", 0, 0, kDay),
                               .from = get(object, "from", 0, 0, kDay),
                               .to = get(object, "to", 0, 0, whole > 0 ? whole : kDay),
                               .whole = whole,
                               .volume = get(object, "volume", 0.5, 0, 3),
                               .fade = get(object, "fade", 0, 0, 10)};
        if (!music.file.isEmpty() && music.to - music.from >= kShortest) {
            project.music << music;
        }
    });
    return project;
}

QJsonObject projectJson(const VideoProject& project) {
    QJsonArray clips;
    for (const VideoClip& clip : project.clips) {
        clips << QJsonObject{{u"file"_s, clip.file},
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
                             {u"transitionLength"_s, clip.transitionLength}};
    }
    QJsonArray texts;
    for (const VideoText& text : project.texts) {
        texts << QJsonObject{{u"text"_s, text.text},   {u"from"_s, text.from},
                             {u"to"_s, text.to},       {u"x"_s, text.x},
                             {u"y"_s, text.y},         {u"size"_s, text.size},
                             {u"color"_s, text.color}, {u"box"_s, text.box}};
    }
    QJsonArray pictures;
    for (const VideoPicture& picture : project.pictures) {
        pictures << QJsonObject{{u"file"_s, picture.file}, {u"from"_s, picture.from},
                                {u"to"_s, picture.to},     {u"x"_s, picture.x},
                                {u"y"_s, picture.y},       {u"width"_s, picture.width}};
    }
    QJsonArray music;
    for (const VideoMusic& piece : project.music) {
        music << QJsonObject{{u"file"_s, piece.file},   {u"at"_s, piece.at},
                             {u"from"_s, piece.from},   {u"to"_s, piece.to},
                             {u"whole"_s, piece.whole}, {u"volume"_s, piece.volume},
                             {u"fade"_s, piece.fade}};
    }
    return {{u"width"_s, project.size.width()},
            {u"height"_s, project.size.height()},
            {u"fps"_s, project.fps},
            {u"background"_s, project.background},
            {u"clips"_s, clips},
            {u"texts"_s, texts},
            {u"pictures"_s, pictures},
            {u"music"_s, music}};
}

bool splitClip(VideoProject& project, double at) {
    // During a transition two clips are shown; the later one is cut.
    for (qsizetype i = project.clips.size() - 1; i >= 0; --i) {
        const double start = project.start(i);
        if (at < start) {
            continue;
        }
        VideoClip first = project.clips.at(i);
        VideoClip second = first;
        first.to = first.from + ((at - start) * first.speed);
        first.transition.clear();
        second.from = first.to;
        if (first.length() < kShortest || second.length() < kShortest) {
            return false;
        }
        project.clips[i] = first;
        project.clips.insert(i + 1, second);
        return true;
    }
    return false;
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
        }
        rest.clips << clip;
    }
    const auto shift = [at](auto& list) {
        for (auto& item : list) {
            item.from = std::max(0.0, item.from - at);
            item.to -= at;
        }
        list.removeIf([](const auto& item) { return item.to <= 0; });
    };
    // The texts keep their places in the list, which their files follow.
    for (VideoText& text : rest.texts) {
        text.from -= at;
        text.to -= at;
    }
    shift(rest.pictures);
    for (VideoMusic& music : rest.music) {
        music.at -= at;
        if (music.at < 0) {
            music.from -= music.at;
            music.at = 0;
        }
    }
    rest.music.removeIf([](const VideoMusic& music) { return music.to - music.from < kShortest; });
    return rest;
}

QStringList videoGraph(const VideoProject& project, const QStringList& textFiles) {
    QStringList arguments;
    QString graph;
    const auto input = [&arguments](const QStringList& before, const QString& file) {
        arguments += before;
        arguments << u"-i"_s << u"file:"_s + file;
    };
    qsizetype inputs = 0;
    for (const VideoClip& clip : project.clips) {
        const QString length = number(clip.to - clip.from);
        input(clip.image ? QStringList{u"-loop"_s, u"1"_s, u"-framerate"_s,
                                       QString::number(project.fps), u"-t"_s, length}
                         : QStringList{u"-ss"_s, number(clip.from), u"-t"_s, length},
              clip.file);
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
    for (qsizetype i = 0; i < project.pictures.size(); ++i) {
        const VideoPicture& picture = project.pictures.at(i);
        input({u"-loop"_s, u"1"_s, u"-framerate"_s, QString::number(project.fps), u"-t"_s,
               number(project.length())},
              picture.file);
        graph += u"[%1:v:0]scale=%2:-1[p%3];"_s.arg(inputs++)
                     .arg(std::max(2, static_cast<int>(picture.width * project.size.width())))
                     .arg(i);
        graph +=
            u"[%1][p%2]overlay=x=W*%3-w/2:y=H*%4-h/2:enable='between(t,%5,%6)'[vp%2];"_s.arg(video)
                .arg(i)
                .arg(number(picture.x), number(picture.y), number(picture.from),
                     number(picture.to));
        video = u"vp%1"_s.arg(i);
    }
    for (qsizetype i = 0; i < std::min(project.texts.size(), textFiles.size()); ++i) {
        const VideoText& text = project.texts.at(i);
        if (text.text.trimmed().isEmpty()) {
            continue;
        }
        graph +=
            u"[%1]drawtext=textfile=%2:expansion=none:font=Sans:fontcolor=0x%3:fontsize=%4:"
            "x=w*%5-tw/2:y=h*%6-th/2:enable='between(t,%7,%8)'%9[vt"_s.arg(
                video, escaped(textFiles.at(i)), text.color.sliced(1),
                QString::number(std::max(4, static_cast<int>(text.size * project.size.height()))),
                number(text.x), number(text.y), number(text.from), number(text.to),
                text.box ? u":box=1:boxcolor=0x000000@0.6:boxborderw=12"_s : QString()) +
            QString::number(i) + u"];"_s;
        video = u"vt%1"_s.arg(i);
    }
    QString mixed = u'[' + sound + u']';
    for (qsizetype i = 0; i < project.music.size(); ++i) {
        const VideoMusic& music = project.music.at(i);
        const double length = music.to - music.from;
        input({u"-ss"_s, number(music.from), u"-t"_s, number(length)}, music.file);
        const double fade = std::min(music.fade, length / 2);
        QString chain = u"[%1:a:0]asetpts=PTS-STARTPTS,volume=%2,aresample=48000,"
                        "aformat=sample_fmts=fltp:channel_layouts=stereo,"_s.arg(inputs++)
                            .arg(number(music.volume));
        if (fade > 0) {
            chain += u"afade=t=in:d=%1,afade=t=out:st=%2:d=%1,"_s.arg(number(fade),
                                                                      number(length - fade));
        }
        graph +=
            chain + u"adelay=%1:all=1[m%2];"_s.arg(static_cast<qint64>(music.at * 1000)).arg(i);
        mixed += u"[m%1]"_s.arg(i);
    }
    graph += u"[%1]null[v];"_s.arg(video);
    graph +=
        mixed + (project.music.isEmpty()
                     ? u"anull[a]"_s
                     : u"amix=inputs=%1:duration=first:normalize=0,alimiter=limit=0.95[a]"_s.arg(
                           project.music.size() + 1));
    return arguments << u"-filter_complex"_s << graph;
}

} // namespace daylayer::core
