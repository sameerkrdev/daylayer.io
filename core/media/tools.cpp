// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/media/tools.h"

#include "core/media/downloads.h"

#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <cmath>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

QString number(double value) {
    return QString::number(value, 'f', 3);
}

QString text(const QVariantMap& options, const char* key, const QString& otherwise = {}) {
    return options.value(QString::fromLatin1(key), otherwise).toString();
}

// What `table` has for the option, or for `otherwise` if it is none of its words.
QString oneOf(const QHash<QString, QString>& table, const QString& word, const QString& otherwise) {
    return table.value(word, table.value(otherwise));
}

QStringList ffmpeg(const QStringList& before, const QList<MediaFile>& files) {
    QStringList result{u"-nostdin"_s, u"-hide_banner"_s, u"-n"_s,    u"-loglevel"_s,
                       u"error"_s,    u"-progress"_s,    u"pipe:1"_s};
    result += before;
    for (const MediaFile& file : files) {
        result << u"-i"_s << u"file:"_s + file.path;
    }
    return result;
}

// H.264 and AAC in an MP4 that starts to play while it loads.
QStringList mp4(int quality) {
    return {u"-c:v"_s,      u"libx264"_s,   u"-preset"_s,
            u"fast"_s,      u"-crf"_s,      QString::number(quality),
            u"-pix_fmt"_s,  u"yuv420p"_s,   u"-c:a"_s,
            u"aac"_s,       u"-b:a"_s,      u"160k"_s,
            u"-movflags"_s, u"+faststart"_s};
}

// Even numbers of pixels, which H.264 needs.
const QString kEven = u"scale=trunc(iw/2)*2:trunc(ih/2)*2"_s;

QStringList soundCodec(const QString& ending) {
    if (ending == u".mp3") {
        return {u"-c:a"_s, u"libmp3lame"_s, u"-q:a"_s, u"2"_s};
    }
    if (ending == u".opus") {
        return {u"-c:a"_s, u"libopus"_s, u"-b:a"_s, u"128k"_s};
    }
    if (ending == u".m4a") {
        return {u"-c:a"_s, u"aac"_s, u"-b:a"_s, u"192k"_s};
    }
    return {}; // WAV and FLAC lose nothing.
}

// Speeds from a quarter to four times; atempo takes half to a hundred, and sounds best in steps.
QString tempo(double speed) {
    QStringList steps;
    while (speed < 0.5) {
        steps << u"atempo=0.5"_s;
        speed /= 0.5;
    }
    while (speed > 2) {
        steps << u"atempo=2"_s;
        speed /= 2;
    }
    return (steps << u"atempo="_s + number(speed)).join(u',');
}

MediaCommand compress(const QList<MediaFile>& files, const QVariantMap& options,
                      const QString& target) {
    const MediaInfo& info = files.constFirst().info;
    MediaCommand command{.program = u"ffmpeg"_s, .arguments = ffmpeg({}, files), .problem = {}};
    const int height = text(options, "height").toInt();
    QString scale = kEven;
    if (height > 0) {
        scale = u"scale=-2:'min(%1,trunc(ih/2)*2)'"_s.arg(height);
    }
    const double megabytes = text(options, "megabytes").toDouble();
    command.arguments << u"-vf"_s << scale;
    if (megabytes > 0) {
        constexpr double kBits = 8.0 * 1000 * 1000;
        constexpr double kRoom = 0.94; // For the container, and the encoder is not exact.
        constexpr double kSound = 96000;
        constexpr double kLeast = 60000;
        const double all = info.seconds > 0 ? megabytes * kBits * kRoom / info.seconds : 0;
        const double picture = all - (info.audio ? kSound : 0);
        if (picture < kLeast) {
            command.problem = u"size"_s;
            return command;
        }
        const QString rate = QString::number(static_cast<qint64>(picture));
        command.arguments += mp4(23);
        const qsizetype crf = command.arguments.lastIndexOf(u"-crf"_s);
        command.arguments[crf] = u"-b:v"_s;
        command.arguments[crf + 1] = rate;
        command.arguments[command.arguments.lastIndexOf(u"160k"_s)] = u"96k"_s;
        command.arguments << u"-maxrate"_s << rate << u"-bufsize"_s
                          << QString::number(static_cast<qint64>(picture * 2));
    } else {
        static const QHash<QString, QString> crf{
            {u"small"_s, u"32"_s}, {u"middle"_s, u"28"_s}, {u"good"_s, u"23"_s}};
        command.arguments += mp4(oneOf(crf, text(options, "quality"), u"middle"_s).toInt());
    }
    command.arguments << u"file:"_s + target;
    return command;
}

// Pictures and all else that yt-dlp does not know. `target` is a folder with "/" at its end.
MediaCommand gallery(const QVariantMap& options, const QStringList& links, const QString& target) {
    MediaCommand command{.program = u"gallery-dl"_s, .arguments = {}, .problem = {}};
    // Not the user's own settings, which could run programs.
    command.arguments << u"--config-ignore"_s << u"--no-input"_s << u"--no-mtime"_s
                      << browserArguments(text(options, "browser"));
    // Several posts or galleries keep folders of their own: their pictures can have the same names.
    command.arguments << (options.contains(u"links"_s) ? u"--destination"_s : u"--directory"_s)
                      << target;
    if (const QString items = text(options, "items"); !items.isEmpty()) {
        command.arguments << u"--range"_s << items;
    }
    command.count = options.value(u"count"_s).toInt();
    command.arguments << u"--"_s << links;
    return command;
}

// `target` is the start of the file's name, or with "items" or "links" a folder.
MediaCommand download(const QVariantMap& options, QString target) {
    MediaCommand command{.program = u"yt-dlp"_s, .arguments = {}, .problem = {}};
    const QString format = text(options, "format");
    const QString items = text(options, "items");
    QStringList links = options.value(u"links"_s).toStringList(); // Lists inside the page's list.
    const bool many = !items.isEmpty() || !links.isEmpty();
    if (links.isEmpty()) {
        links << text(options, "link");
    }
    for (QString& link : links) {
        link = downloadLink(link).toString(QUrl::FullyEncoded);
    }
    if (links.contains(QString()) || (!format.isEmpty() && !isDownloadFormat(format)) ||
        (!items.isEmpty() && !isItemRanges(items))) {
        command.problem = u"link"_s;
        return command;
    }
    if (options.value(u"gallery"_s).toBool()) {
        return gallery(options, links, target);
    }
    target.replace(u'%', u"%%"_s); // A single one starts a field of the name.
    command.arguments << runtimeArguments(text(options, "runtime"))
                      << browserArguments(text(options, "browser"));
    // Not the user's own settings, which could run programs.
    command.arguments << u"--ignore-config"_s << u"--newline"_s << u"--no-overwrites"_s
                      << u"--restrict-filenames"_s << u"--no-mtime"_s << u"--progress"_s;
    if (many) {
        command.arguments << u"--yes-playlist"_s << u"--output"_s
                          << target + u"%(playlist_index)03d %(title).120B.%(ext)s"_s;
        if (!items.isEmpty()) {
            command.arguments << u"--playlist-items"_s << items;
        }
    } else { // One video, never a whole list.
        command.arguments << u"--no-playlist"_s << u"--print"_s
                          << u"after_move:saved:%(filepath)s"_s << u"--output"_s
                          << target + u"%(title).120B.%(ext)s"_s;
    }
    const QString what = text(options, "what", u"1080"_s);
    if (what == u"sound") {
        command.arguments << u"--extract-audio"_s << u"--audio-format"_s << u"mp3"_s;
    } else if (!format.isEmpty()) { // One of downloadInfo().
        command.arguments << u"--format"_s << format << u"--merge-output-format"_s << u"mp4/mkv"_s;
    } else {
        const int height = what.toInt();
        const QString most = height > 0 ? u"[height<=%1]"_s.arg(height) : QString();
        command.arguments << u"--format"_s
                          << u"bv*%1[ext=mp4]+ba[ext=m4a]/bv*%1+ba/b%1/b"_s.arg(most)
                          << u"--merge-output-format"_s << (height > 0 ? u"mp4"_s : u"mp4/mkv"_s);
    }
    if (options.value(u"subtitles"_s).toBool()) {
        command.arguments << u"--write-subs"_s << u"--convert-subs"_s << u"srt"_s;
    }
    command.arguments << u"--"_s << links;
    return command;
}

// Joined in turn, all as large as the first one; those without sound get silence.
MediaCommand merge(const QList<MediaFile>& files, const QString& target) {
    MediaCommand command{.program = u"ffmpeg"_s, .arguments = ffmpeg({}, files), .problem = {}};
    const QSize first = files.constFirst().info.size;
    const int width = std::max(2, first.width() / 2 * 2);
    const int height = std::max(2, first.height() / 2 * 2);
    QString graph;
    QString joined;
    for (qsizetype i = 0; i < files.size(); ++i) {
        const MediaInfo& info = files.at(i).info;
        command.seconds += info.seconds;
        graph += u"[%1:v:0]scale=%2:%3:force_original_aspect_ratio=decrease,pad=%2:%3:-1:-1,"
                 "setsar=1,fps=30,format=yuv420p[v%1];"_s.arg(i)
                     .arg(width)
                     .arg(height);
        graph +=
            info.audio
                ? u"[%1:a:0]aresample=48000,aformat=channel_layouts=stereo[a%1];"_s.arg(i)
                : u"anullsrc=r=48000:cl=stereo,atrim=0:%2[a%1];"_s.arg(i).arg(number(info.seconds));
        joined += u"[v%1][a%1]"_s.arg(i);
    }
    graph += joined + u"concat=n=%1:v=1:a=1[v][a]"_s.arg(files.size());
    command.arguments << u"-filter_complex"_s << graph << u"-map"_s << u"[v]"_s << u"-map"_s
                      << u"[a]"_s << mp4(21) << u"file:"_s + target;
    return command;
}

MediaCommand crop(const QList<MediaFile>& files, const QVariantMap& options,
                  const QString& target) {
    const QSize size = files.constFirst().info.size;
    const QStringList shape = text(options, "shape", u"1:1"_s).split(u':');
    const double wanted = shape.value(0).toDouble() / std::max(0.01, shape.value(1).toDouble());
    MediaCommand command{.program = u"ffmpeg"_s, .arguments = ffmpeg({}, files), .problem = {}};
    if (size.isEmpty() || wanted <= 0) {
        command.problem = u"size"_s;
        return command;
    }
    const double now = static_cast<double>(size.width()) / size.height();
    const int width =
        static_cast<int>(now > wanted ? size.height() * wanted : size.width()) / 2 * 2;
    const int height =
        static_cast<int>(now > wanted ? size.height() : size.width() / wanted) / 2 * 2;
    // Which part stays: "start" is the left or the top.
    static const QHash<QString, QString> parts{
        {u"start"_s, u"0"_s}, {u"middle"_s, u"0.5"_s}, {u"end"_s, u"1"_s}};
    const QString part = oneOf(parts, text(options, "part"), u"middle"_s);
    command.arguments << u"-vf"_s
                      << u"crop=%1:%2:(iw-ow)*%3:(ih-oh)*%3"_s.arg(width).arg(height).arg(part)
                      << mp4(21) << u"file:"_s + target;
    return command;
}

MediaCommand withPdf(const QString& tool, const QList<MediaFile>& files, const QVariantMap& options,
                     const QString& target) {
    const QString& first = files.constFirst().path;
    if (tool == u"pdf-merge") {
        QStringList paths;
        for (const MediaFile& file : files) {
            paths << file.path;
        }
        return {.program = u"pdfunite"_s, .arguments = paths << target, .problem = {}};
    }
    if (tool == u"pdf-split") {
        return {.program = u"pdfseparate"_s,
                .arguments = {first, QString(target).replace(u'%', u"%%"_s) + u"%d.pdf"_s},
                .problem = {}};
    }
    if (tool == u"pdf-images") {
        const bool jpeg = text(options, "format") == u"jpg";
        return {.program = u"pdftoppm"_s,
                .arguments = {jpeg ? u"-jpeg"_s : u"-png"_s, u"-r"_s, u"150"_s, first, target},
                .problem = {}};
    }
    if (tool == u"pdf-text") {
        return {
            .program = u"pdftotext"_s, .arguments = {u"-layout"_s, first, target}, .problem = {}};
    }
    static const QHash<QString, QString> settings{
        {u"small"_s, u"/screen"_s}, {u"middle"_s, u"/ebook"_s}, {u"good"_s, u"/printer"_s}};
    return {
        .program = u"gs"_s,
        .arguments = {u"-q"_s, u"-dSAFER"_s, u"-dBATCH"_s, u"-dNOPAUSE"_s, u"-sDEVICE=pdfwrite"_s,
                      u"-dPDFSETTINGS="_s + oneOf(settings, text(options, "quality"), u"middle"_s),
                      // "%" would number the pages.
                      u"-sOutputFile="_s + QString(target).replace(u'%', u"%%"_s), u"-f"_s, first},
        .problem = {}};
}

// The options of FFmpeg for a tool: what goes before the input, and after it.
struct Recipe {
    QStringList before;
    QStringList after;
    double seconds = 0;
    QString problem;
};

Recipe toVideo(const MediaInfo& /*info*/, const QVariantMap& options, const QString& /*file*/) {
    const QString ending = mediaEnding(u"to-video"_s, options, {});
    Recipe recipe{.before = {}, .after = {u"-vf"_s, kEven}, .problem = {}};
    if (ending == u".webm") {
        recipe.after << u"-c:v"_s << u"libvpx-vp9"_s << u"-crf"_s << u"32"_s << u"-b:v"_s << u"0"_s
                     << u"-row-mt"_s << u"1"_s << u"-c:a"_s << u"libopus"_s;
        return recipe;
    }
    recipe.after += mp4(20);
    if (ending == u".mkv") {
        recipe.after.remove(recipe.after.size() - 2, 2); // "-movflags" is for MP4.
    }
    return recipe;
}

Recipe toGif(const MediaInfo& /*info*/, const QVariantMap& options, const QString& /*file*/) {
    return {.before = {},
            .after = {u"-vf"_s,
                      u"fps=%1,scale='min(%2,iw)':-1:flags=lanczos,split[a][b];"
                      "[a]palettegen=stats_mode=single[p];[b][p]paletteuse=new=1"_s
                          .arg(std::clamp(text(options, "fps", u"12"_s).toInt(), 1, 50))
                          .arg(std::clamp(text(options, "width", u"640"_s).toInt(), 16, 4096))},
            .problem = {}};
}

Recipe toSound(const MediaInfo& info, const QVariantMap& options, const QString& /*file*/) {
    return {.before = {},
            .after = QStringList{u"-vn"_s} + soundCodec(mediaEnding(u"to-sound"_s, options, {})),
            .problem = info.audio ? QString() : u"sound"_s};
}

Recipe cleanSound(const MediaInfo& info, const QVariantMap& options, const QString& file) {
    return {.before = {},
            .after = QStringList{u"-af"_s,
                                 u"highpass=f=80,afftdn=nf=-25,loudnorm=I=-16:TP=-1.5:LRA=11"_s,
                                 u"-ar"_s, u"48000"_s} +
                     (info.video ? QStringList{u"-c:v"_s, u"copy"_s, u"-c:a"_s, u"aac"_s}
                                 : soundCodec(mediaEnding(u"clean-sound"_s, options, file))),
            .problem = info.audio ? QString() : u"sound"_s};
}

Recipe mute(const MediaInfo& /*info*/, const QVariantMap& /*options*/, const QString& /*file*/) {
    return {.before = {},
            .after = {u"-map"_s, u"0:v"_s, u"-map"_s, u"0:s?"_s, u"-c"_s, u"copy"_s},
            .problem = {}};
}

Recipe resize(const MediaInfo& /*info*/, const QVariantMap& options, const QString& /*file*/) {
    const int height = std::clamp(text(options, "height", u"720"_s).toInt(), 16, 4320) / 2 * 2;
    return {.before = {},
            .after = QStringList{u"-vf"_s, u"scale=-2:%1"_s.arg(height)} + mp4(21),
            .problem = {}};
}

Recipe rotate(const MediaInfo& /*info*/, const QVariantMap& options, const QString& /*file*/) {
    static const QHash<QString, QString> turns{{u"right"_s, u"transpose=1,"_s},
                                               {u"left"_s, u"transpose=2,"_s},
                                               {u"around"_s, u"hflip,vflip,"_s},
                                               {u"mirror"_s, u"hflip,"_s}};
    return {.before = {},
            .after =
                QStringList{u"-vf"_s, oneOf(turns, text(options, "turn"), u"right"_s) + kEven} +
                mp4(20),
            .problem = {}};
}

Recipe speed(const MediaInfo& info, const QVariantMap& options, const QString& /*file*/) {
    const double times = std::clamp(text(options, "speed", u"2"_s).toDouble(), 0.25, 4.0);
    Recipe recipe{.before = {},
                  .after = {u"-vf"_s, u"setpts=PTS/%1,"_s.arg(number(times)) + kEven},
                  .seconds = info.seconds / times,
                  .problem = {}};
    if (info.audio) {
        recipe.after << u"-af"_s << tempo(times);
    }
    recipe.after += mp4(21);
    return recipe;
}

Recipe thumbnail(const MediaInfo& info, const QVariantMap& options, const QString& /*file*/) {
    double at = std::max(0.0, clockSeconds(text(options, "at", u"0"_s)));
    if (info.seconds > 0) {
        at = std::min(at, std::max(0.0, info.seconds - 0.5));
    }
    return {.before = {u"-ss"_s, number(at)},
            .after = {u"-frames:v"_s, u"1"_s, u"-update"_s, u"1"_s},
            .problem = {}};
}

Recipe getSubtitles(const MediaInfo& info, const QVariantMap& /*options*/,
                    const QString& /*file*/) {
    return {.before = {},
            .after = {u"-map"_s, u"0:s:0"_s},
            .problem = info.subtitles > 0 ? QString() : u"subtitles"_s};
}

Recipe trim(const MediaInfo& info, const QVariantMap& options, const QString& file) {
    const QString end = text(options, "end").trimmed();
    const double from = std::max(0.0, clockSeconds(text(options, "start", u"0"_s)));
    const double to = end.isEmpty() ? info.seconds : clockSeconds(end);
    const bool possible = to > from && (info.seconds <= 0 || from < info.seconds);
    return {.before = {u"-ss"_s, number(from), u"-t"_s, number(to - from)},
            .after = info.video ? QStringList{u"-vf"_s, kEven} + mp4(20)
                                : soundCodec(mediaEnding(u"trim"_s, options, file)),
            .seconds = to - from,
            .problem = possible ? QString() : u"time"_s};
}

// Tools that make a video, a sound or a picture of one file.
MediaCommand withFfmpeg(const QString& tool, const QList<MediaFile>& files,
                        const QVariantMap& options, const QString& target) {
    using Maker = Recipe (*)(const MediaInfo&, const QVariantMap&, const QString&);
    static const QHash<QString, Maker> makers{{u"to-video"_s, toVideo},
                                              {u"to-gif"_s, toGif},
                                              {u"to-sound"_s, toSound},
                                              {u"clean-sound"_s, cleanSound},
                                              {u"mute"_s, mute},
                                              {u"resize"_s, resize},
                                              {u"rotate"_s, rotate},
                                              {u"speed"_s, speed},
                                              {u"thumbnail"_s, thumbnail},
                                              {u"trim"_s, trim},
                                              {u"get-subtitles"_s, getSubtitles}};
    const Maker maker = makers.value(tool);
    if (maker == nullptr) {
        return {};
    }
    const Recipe recipe = maker(files.constFirst().info, options, files.constFirst().path);
    return {.program = u"ffmpeg"_s,
            .arguments = ffmpeg(recipe.before, files) + recipe.after << u"file:"_s + target,
            .seconds = recipe.seconds,
            .problem = recipe.problem};
}

} // namespace

const QList<MediaTool>& mediaTools() {
    static const QList<MediaTool> list{
        {.id = u"download"_s, .takes = u"link"_s},
        {.id = u"compress"_s, .takes = u"video"_s},
        {.id = u"to-video"_s, .takes = u"video"_s},
        {.id = u"to-gif"_s, .takes = u"video"_s},
        {.id = u"to-sound"_s, .takes = u"sound"_s},
        {.id = u"trim"_s, .takes = u"sound"_s},
        {.id = u"merge"_s, .takes = u"video"_s, .joins = true},
        {.id = u"crop"_s, .takes = u"video"_s},
        {.id = u"resize"_s, .takes = u"video"_s},
        {.id = u"rotate"_s, .takes = u"video"_s},
        {.id = u"speed"_s, .takes = u"video"_s},
        {.id = u"mute"_s, .takes = u"video"_s},
        {.id = u"clean-sound"_s, .takes = u"sound"_s},
        {.id = u"thumbnail"_s, .takes = u"video"_s},
        {.id = u"get-subtitles"_s, .takes = u"video"_s},
        {.id = u"image"_s, .takes = u"image"_s},
        {.id = u"image-pdf"_s, .takes = u"image"_s, .joins = true},
        {.id = u"pdf-merge"_s, .takes = u"pdf"_s, .joins = true},
        {.id = u"pdf-split"_s, .takes = u"pdf"_s},
        {.id = u"pdf-compress"_s, .takes = u"pdf"_s},
        {.id = u"pdf-images"_s, .takes = u"pdf"_s},
        {.id = u"pdf-text"_s, .takes = u"pdf"_s},
    };
    return list;
}

QString mediaEnding(const QString& tool, const QVariantMap& options, const QString& file) {
    const QString own = u'.' + QFileInfo(file).suffix().toLower();
    const QString format = text(options, "format");
    if (tool == u"to-video") {
        return format == u"webm" || format == u"mkv" ? u'.' + format : u".mp4"_s;
    }
    if (tool == u"to-sound") {
        static const QStringList known{u"mp3"_s, u"m4a"_s, u"opus"_s, u"flac"_s, u"wav"_s};
        return known.contains(format) ? u'.' + format : u".mp3"_s;
    }
    if (tool == u"trim" || tool == u"clean-sound") {
        static const QStringList sounds{u".mp3"_s, u".m4a"_s, u".opus"_s, u".flac"_s, u".wav"_s};
        return tool == u"trim" && !sounds.contains(own) ? u".mp4"_s : own;
    }
    if (tool == u"image") {
        static const QStringList known{u"png"_s,  u"jpg"_s, u"webp"_s, u"avif"_s, u"jxl"_s,
                                       u"tiff"_s, u"bmp"_s, u"ico"_s,  u"gif"_s};
        return known.contains(format) ? u'.' + format : u".png"_s;
    }
    static const QHash<QString, QString> endings{
        {u"to-gif"_s, u".gif"_s},       {u"mute"_s, own},
        {u"thumbnail"_s, u".png"_s},    {u"get-subtitles"_s, u".srt"_s},
        {u"image-pdf"_s, u".pdf"_s},    {u"pdf-merge"_s, u".pdf"_s},
        {u"pdf-compress"_s, u".pdf"_s}, {u"pdf-text"_s, u".txt"_s},
        {u"pdf-split"_s, QString()},    {u"pdf-images"_s, QString()},
        {u"download"_s, QString()}};
    return endings.value(tool, u".mp4"_s);
}

MediaCommand mediaCommand(const QString& tool, const QList<MediaFile>& files,
                          const QVariantMap& options, const QString& target) {
    if (tool == u"download") {
        return download(options, target);
    }
    if (files.isEmpty()) {
        return {};
    }
    if (tool.startsWith(u"pdf-")) {
        return withPdf(tool, files, options, target);
    }
    MediaCommand command;
    if (tool == u"merge") {
        command = merge(files, target);
    } else if (tool == u"crop") {
        command = crop(files, options, target);
    } else if (tool == u"compress") {
        command = compress(files, options, target);
    } else {
        command = withFfmpeg(tool, files, options, target);
    }
    if (command.seconds <= 0) {
        command.seconds = files.constFirst().info.seconds;
    }
    return command;
}

double clockSeconds(const QString& text) {
    double seconds = 0;
    const QStringList parts = text.trimmed().split(u':');
    if (parts.size() > 3) {
        return -1;
    }
    for (const QString& part : parts) {
        bool ok = false;
        const double value = part.toDouble(&ok);
        if (!ok || value < 0 || !std::isfinite(value)) {
            return -1;
        }
        seconds = (seconds * 60) + value;
    }
    return seconds;
}

double progressSeconds(const QByteArray& line) {
    constexpr QByteArrayView kTime("out_time_us=");
    if (!line.startsWith(kTime)) {
        return -1;
    }
    bool ok = false;
    const double value = line.sliced(kTime.size()).trimmed().toDouble(&ok);
    return ok ? value / 1e6 : -1;
}

std::pair<int, int> downloadPlace(const QByteArray& line) {
    static const QRegularExpression place(u"^\\[download\\] Downloading item (\\d+) of (\\d+)"_s);
    const QRegularExpressionMatch found = place.match(QString::fromUtf8(line));
    return {found.captured(1).toInt(), found.captured(2).toInt()};
}

double downloadPart(const QByteArray& line) {
    if (!line.startsWith("[download]")) {
        return -1;
    }
    const qsizetype percent = line.indexOf('%');
    if (percent < 0) {
        return -1;
    }
    bool ok = false;
    const double value = line.sliced(10, percent - 10).trimmed().toDouble(&ok);
    return ok ? value / 100 : -1;
}

} // namespace daylayer::core
