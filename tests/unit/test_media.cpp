// SPDX-License-Identifier: GPL-3.0-or-later
// The media tools and the video editor's graph. Where FFmpeg is installed, both really run it.
#include "core/media/downloads.h"
#include "core/media/media_info.h"
#include "core/media/timeline.h"
#include "core/media/tools.h"

#include <QDir>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QPoint>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>
#include <cstring>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

class TestMedia : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void readsClocks();
    void refusesOddLinks();
    void refusesWhatCannotWork();
    void listsDownloads();
    void listsPlaylists();
    void listsPictures();
    void downloadsSeveral();
    void readsProgress();
    void everyToolRuns_data();
    void everyToolRuns();
    void hitsTheWantedSize();
    void pdfToolsRun();
    void putsAProjectRight();
    void startsInTheMiddle();
    void makesAVideo();
    void keepsAProject();
    void drawsEffects_data();
    void drawsEffects();
    void makesMusicQuieter();
    void exports_data();
    void exports();
    void freezes();
    void cutsAClip();
    void hasTracks();
    void findsPeaks();
    void readsSubtitles();

private: // NOLINT(readability-redundant-access-specifiers)
    [[nodiscard]] QString at(const QString& name) const { return m_dir.filePath(name); }
    static QByteArray run(const QString& program, const QStringList& arguments, bool& ok);
    [[nodiscard]] static MediaInfo probe(const QString& path);
    [[nodiscard]] MediaFile file(const QString& name) const {
        return {.path = at(name), .info = probe(at(name))};
    }
    [[nodiscard]] QJsonObject project() const;
    // The picture at `at` as 320 × 180 pixels of red, green and blue.
    [[nodiscard]] QByteArray pictureAt(const VideoProject& project, double at) const;

    QTemporaryDir m_dir;
    bool m_ffmpeg = false;
};

QByteArray TestMedia::run(const QString& program, const QStringList& arguments, bool& ok) {
    QProcess process;
    process.start(program, arguments);
    ok = process.waitForFinished(60000) && process.exitStatus() == QProcess::NormalExit &&
         process.exitCode() == 0;
    const QByteArray output = process.readAllStandardOutput();
    if (!ok) {
        qWarning().noquote() << process.readAllStandardError().right(1500);
    }
    return output;
}

MediaInfo TestMedia::probe(const QString& path) {
    bool ok = false;
    return mediaInfo(run(u"ffprobe"_s, probeArguments(path), ok));
}

void TestMedia::initTestCase() {
    m_ffmpeg = !QStandardPaths::findExecutable(u"ffmpeg"_s).isEmpty() &&
               !QStandardPaths::findExecutable(u"ffprobe"_s).isEmpty();
    if (!m_ffmpeg) {
        return;
    }
    // A name that would be an option, a protocol or a graph if it were not handled.
    const QStringList quiet{u"-nostdin"_s, u"-loglevel"_s, u"error"_s,
                            u"-f"_s,       u"lavfi"_s,     u"-i"_s};
    bool ok = false;
    run(u"ffmpeg"_s,
        quiet + QStringList{u"testsrc=s=321x241:r=25:d=3"_s, u"-f"_s, u"lavfi"_s, u"-i"_s,
                            u"sine=d=3"_s, u"-c:v"_s, u"libx264"_s, u"-pix_fmt"_s, u"yuv444p"_s,
                            u"file:"_s + at(u"-a:b, 'c' [d].mkv"_s)},
        ok);
    QVERIFY(ok);
    run(u"ffmpeg"_s, quiet + QStringList{u"testsrc2=s=640x360:r=30:d=2"_s, at(u"silent.mp4"_s)},
        ok);
    QVERIFY(ok);
    run(u"ffmpeg"_s, quiet + QStringList{u"sine=f=300:d=4"_s, at(u"music.mp3"_s)}, ok);
    QVERIFY(ok);
    run(u"ffmpeg"_s,
        quiet + QStringList{u"color=red:s=100x50"_s, u"-frames:v"_s, u"1"_s, at(u"red.png"_s)}, ok);
    QVERIFY(ok);
    // Red and green above blue and white.
    run(u"ffmpeg"_s,
        quiet + QStringList{u"color=red:s=160x90[a];color=lime:s=160x90[b];color=blue:s=160x90[c];"
                            "color=white:s=160x90[d];[a][b][c][d]xstack=inputs=4:"
                            "layout=0_0|w0_0|0_h0|w0_h0"_s,
                            u"-frames:v"_s, u"1"_s, at(u"four.png"_s)},
        ok);
    QVERIFY(ok);
}

void TestMedia::readsClocks() {
    QCOMPARE(clockSeconds(u"90"_s), 90);
    QCOMPARE(clockSeconds(u" 1:30 "_s), 90);
    QCOMPARE(clockSeconds(u"1:00:01.5"_s), 3601.5);
    QVERIFY(clockSeconds(u""_s) < 0);
    QVERIFY(clockSeconds(u"-5"_s) < 0);
    QVERIFY(clockSeconds(u"1:2:3:4"_s) < 0);
    QVERIFY(clockSeconds(u"nan"_s) < 0);
}

void TestMedia::refusesOddLinks() {
    const auto problem = [](const QString& link) {
        return mediaCommand(u"download"_s, {}, {{u"link"_s, link}}, u"/tmp/"_s).problem;
    };
    for (const QString& link : {u"file:///etc/passwd"_s, u"--exec=ls"_s, u"javascript:1"_s, u""_s,
                                u"ftp://example.org/a"_s, u"https://"_s}) {
        QCOMPARE(problem(link), u"link"_s);
    }
    const MediaCommand good =
        mediaCommand(u"download"_s, {}, {{u"link"_s, u"https://example.org/v?a=1"_s}}, u"/tmp/"_s);
    QVERIFY(good.problem.isEmpty());
    // The link is the last one, after the end of the options.
    QCOMPARE(good.arguments.sliced(good.arguments.size() - 2),
             (QStringList{u"--"_s, u"https://example.org/v?a=1"_s}));
    QVERIFY(good.arguments.contains(u"--ignore-config"_s));
}

void TestMedia::refusesWhatCannotWork() {
    const MediaFile video{.path = u"/a.mp4"_s, .info = {.seconds = 60, .video = true}};
    const auto problem = [&video](const QString& tool, const QVariantMap& options) {
        return mediaCommand(tool, {video}, options, u"/b"_s).problem;
    };
    QCOMPARE(problem(u"trim"_s, {{u"start"_s, u"30"_s}, {u"end"_s, u"10"_s}}), u"time"_s);
    QCOMPARE(problem(u"trim"_s, {{u"start"_s, u"70"_s}}), u"time"_s);
    QCOMPARE(problem(u"compress"_s, {{u"megabytes"_s, 0.1}}), u"size"_s);
    QCOMPARE(problem(u"to-sound"_s, {}), u"sound"_s);
    QCOMPARE(problem(u"get-subtitles"_s, {}), u"subtitles"_s);
}

void TestMedia::listsDownloads() {
    const QByteArray page = R"({"title": "A <b>name</b>", "uploader": "Someone", "duration": 100,
        "extractor_key": "Site", "thumbnail": "https://example.org/a.jpg", "formats": [
        {"format_id": "sb0", "ext": "mhtml", "vcodec": "none", "acodec": "none", "height": 90},
        {"format_id": "140-drc", "ext": "m4a", "vcodec": "none", "acodec": "mp4a", "tbr": 129},
        {"format_id": "140", "ext": "m4a", "vcodec": "none", "acodec": "mp4a", "tbr": 129,
         "filesize": 1000, "language": "en"},
        {"format_id": "251", "ext": "webm", "vcodec": "none", "acodec": "opus", "tbr": 143},
        {"format_id": "617", "ext": "mp4", "vcodec": "vp09", "acodec": "none", "height": 1080,
         "fps": 60, "tbr": 9000, "protocol": "m3u8_native"},
        {"format_id": "303", "ext": "webm", "vcodec": "vp9", "acodec": "none", "height": 1080,
         "fps": 60, "tbr": 1700, "filesize": 5000},
        {"format_id": "299", "ext": "mp4", "vcodec": "avc1", "acodec": "none", "height": 1080,
         "fps": 60, "tbr": 1600, "filesize": 4000},
        {"format_id": "18", "ext": "mp4", "vcodec": "avc1", "acodec": "mp4a", "height": 360,
         "fps": 30, "tbr": 500},
        {"format_id": "--exec=x", "ext": "mp4", "vcodec": "avc1", "acodec": "mp4a", "height": 720}],
        "thumbnails": [{"url": "https://example.org/s.webp", "width": 100, "height": 50},
                       {"url": "https://example.org/l.jpg", "width": 200, "height": 100},
                       {"url": "file:///etc/passwd", "width": 300, "height": 100}]})";
    const DownloadInfo info = downloadInfo(page);
    QCOMPARE(info.title, u"A <b>name</b>"_s);
    QCOMPARE(info.height, 1080);
    QCOMPARE(info.videos.size(), 2);
    QCOMPARE(info.videos.at(0).name, u"1080p60"_s);
    QCOMPARE(info.videos.at(0).format, u"299+140"_s); // A whole MP4 before a larger one in pieces.
    QCOMPARE(info.videos.at(0).bytes, 5000);
    QCOMPARE(info.videos.at(1).name, u"360p"_s);
    QCOMPARE(info.videos.at(1).format, u"18"_s);
    QCOMPARE(info.silent.size(), 1);
    QCOMPARE(info.silent.at(0).format, u"299"_s);
    QCOMPARE(info.sounds.size(), 2);
    QCOMPARE(info.sounds.at(1).name, u"129 kbps · English"_s);
    QCOMPARE(info.pictures.size(), 2);
    QCOMPARE(info.pictures.at(0).name, u"200 × 100"_s);
    QVERIFY(downloadInfo("no json").videos.isEmpty());

    QVERIFY(isDownloadFormat(u"299+140"_s));
    QVERIFY(isDownloadFormat(u"hls-1.2_a"_s));
    for (const QString& odd : {u"-x"_s, u"a b"_s, u"best[height>1]"_s, u""_s, u"a+"_s, u"a\n"_s}) {
        QVERIFY2(!isDownloadFormat(odd), qPrintable(odd));
    }
    const QVariantMap options{{u"link"_s, u"https://example.org/v"_s}, {u"format"_s, u"299+140"_s}};
    const MediaCommand command = mediaCommand(u"download"_s, {}, options, u"/tmp/"_s);
    QCOMPARE(command.arguments.at(command.arguments.indexOf(u"--format"_s) + 1), u"299+140"_s);
}

void TestMedia::listsPlaylists() {
    const DownloadInfo info = downloadInfo(R"({"_type": "playlist", "title": "Lessons",
        "uploader": "Someone", "extractor_key": "YoutubeTab", "entries": [
        {"_type": "url", "id": "a", "title": "One", "duration": 61, "thumbnails": [
            {"url": "https://example.org/s.jpg"}, {"url": "https://example.org/l.jpg"}]},
        {"_type": "url", "id": "b", "title": null},
        {"_type": "playlist", "title": "Shorts", "webpage_url": "https://example.org/shorts"}]})");
    QCOMPARE(info.title, u"Lessons"_s);
    QCOMPARE(info.site, u"Youtube"_s);
    QCOMPARE(info.items.size(), 3);
    QCOMPARE(info.items.at(0).seconds, 61);
    QCOMPARE(info.items.at(0).picture, QUrl(u"https://example.org/l.jpg"_s));
    QCOMPARE(info.items.at(1).name, u"b"_s); // Private: the site tells no title.
    QVERIFY(info.items.at(1).list.isEmpty());
    QCOMPARE(info.items.at(2).list, QUrl(u"https://example.org/shorts"_s));
    QVERIFY(info.videos.isEmpty());

    // A post with one video is that video.
    const DownloadInfo post = downloadInfo(R"({"_type": "playlist", "title": "Post", "entries": [
        {"title": "Clip", "formats": [{"format_id": "1", "ext": "mp4", "vcodec": "avc1",
         "acodec": "mp4a", "height": 720}]}]})");
    QVERIFY(post.items.isEmpty());
    QCOMPARE(post.videos.size(), 1);
}

void TestMedia::listsPictures() {
    const DownloadInfo info = galleryInfo(R"([[2, {"category": "site", "title": "A post"}],
        [3, "https://example.org/a.jpg", {"extension": "jpg", "filename": "a", "width": 1920,
         "height": 1080}],
        [3, "https://example.org/b.mp4", {"extension": "mp4"}],
        [6, "https://example.org/other", {}],
        [6, "file:///etc/passwd", {}]])");
    QCOMPARE(info.title, u"A post"_s);
    QCOMPARE(info.items.size(), 3);
    QCOMPARE(info.items.at(0).kind, u"JPG · 1920 × 1080"_s);
    QCOMPARE(info.items.at(0).picture, QUrl(u"https://example.org/a.jpg"_s));
    QCOMPARE(info.items.at(1).name, u"2"_s);
    QVERIFY(info.items.at(1).picture.isEmpty()); // A video, which is no picture to show.
    QCOMPARE(info.items.at(2).list, QUrl(u"https://example.org/other"_s));
    // Several posts: no name of one of them for all.
    QVERIFY(galleryInfo(R"([[2, {"title": "A"}], [2, {"title": "B"}]])").title.isEmpty());
    QVERIFY(galleryInfo(R"([[-1, {"error": "HttpError"}]])").items.isEmpty());
    QVERIFY(galleryInfo("").items.isEmpty());
}

void TestMedia::downloadsSeveral() {
    QCOMPARE(itemRanges({7, 1, 3, 2}), u"1-3,7"_s);
    QCOMPARE(itemRanges({5}), u"5"_s);
    QVERIFY(isItemRanges(u"1-3,7"_s));
    for (const QString& odd : {u""_s, u"1-"_s, u"-1"_s, u"1,--exec=x"_s, u"1\n"_s}) {
        QVERIFY2(!isItemRanges(odd), qPrintable(odd));
    }

    QVariantMap options{{u"link"_s, u"https://example.org/list"_s},
                        {u"items"_s, u"1-3"_s},
                        {u"browser"_s, u"firefox"_s}};
    const auto made = [&options] {
        return mediaCommand(u"download"_s, {}, options, u"/tmp/100% mine/"_s);
    };
    const MediaCommand list = made();
    QCOMPARE(list.program, u"yt-dlp"_s);
    QVERIFY(list.arguments.contains(u"--yes-playlist"_s));
    QVERIFY(list.arguments.contains(u"--ignore-config"_s));
    QCOMPARE(list.arguments.at(list.arguments.indexOf(u"--playlist-items"_s) + 1), u"1-3"_s);
    QCOMPARE(list.arguments.at(list.arguments.indexOf(u"--cookies-from-browser"_s) + 1),
             u"firefox"_s);
    QVERIFY(list.arguments.at(list.arguments.indexOf(u"--output"_s) + 1)
                .startsWith(u"/tmp/100%% mine/%(playlist_index)"));

    options[u"browser"_s] = u"firefox:/etc"_s;
    options[u"gallery"_s] = true;
    const MediaCommand pictures = made();
    QCOMPARE(pictures.program, u"gallery-dl"_s);
    QVERIFY(pictures.arguments.contains(u"--config-ignore"_s));
    QVERIFY(!pictures.arguments.contains(u"--cookies-from-browser"_s)); // Not a known browser.
    QCOMPARE(pictures.arguments.at(pictures.arguments.indexOf(u"--directory"_s) + 1),
             u"/tmp/100% mine/"_s);

    options[u"links"_s] = QStringList{u"https://example.org/a"_s, u"--exec=x"_s};
    QCOMPARE(made().problem, u"link"_s);
    options[u"links"_s] = QStringList{};
    options[u"items"_s] = u"1 --exec=x"_s;
    QCOMPARE(made().problem, u"link"_s);
}

void TestMedia::readsProgress() {
    QCOMPARE(downloadPlace("[download] Downloading item 3 of 12\n"), std::pair(3, 12));
    QCOMPARE(downloadPlace("[download]  42.0% of 10.00MiB").second, 0);
    QCOMPARE(progressSeconds("out_time_us=1500000\n"), 1.5);
    QVERIFY(progressSeconds("out_time_us=N/A") < 0);
    QVERIFY(progressSeconds("frame=3") < 0);
    QCOMPARE(downloadPart("[download]  42.0% of 10.00MiB at 1.00MiB/s"), 0.42);
    QVERIFY(downloadPart("[download] Destination: a.mp4") < 0);
}

void TestMedia::everyToolRuns_data() {
    QTest::addColumn<QVariantMap>("options");
    QTest::addColumn<double>("seconds"); // Of the result; 0 if that does not matter.
    QTest::addColumn<QSize>("size");
    const QSize same(320, 240);
    QTest::newRow("compress") << QVariantMap{{u"quality"_s, u"small"_s}} << 3.0 << same;
    QTest::newRow("to-video") << QVariantMap{} << 3.0 << same;
    QTest::newRow("to-video webm") << QVariantMap{{u"format"_s, u"webm"_s}} << 3.0 << same;
    QTest::newRow("to-video mkv") << QVariantMap{{u"format"_s, u"mkv"_s}} << 3.0 << same;
    QTest::newRow("to-gif") << QVariantMap{{u"width"_s, 100}} << 3.0 << QSize(100, 75);
    QTest::newRow("to-sound") << QVariantMap{} << 3.0 << QSize();
    QTest::newRow("to-sound flac") << QVariantMap{{u"format"_s, u"flac"_s}} << 3.0 << QSize();
    QTest::newRow("trim") << QVariantMap{{u"start"_s, u"0:01"_s}, {u"end"_s, u"2.5"_s}} << 1.5
                          << same;
    QTest::newRow("merge") << QVariantMap{} << 5.0 << same;
    QTest::newRow("crop") << QVariantMap{{u"shape"_s, u"1:1"_s}} << 3.0 << QSize(240, 240);
    QTest::newRow("resize") << QVariantMap{{u"height"_s, 120}} << 3.0 << QSize(160, 120);
    QTest::newRow("rotate") << QVariantMap{} << 3.0 << QSize(240, 320);
    QTest::newRow("speed") << QVariantMap{{u"speed"_s, 3}} << 1.0 << same;
    QTest::newRow("mute") << QVariantMap{} << 3.0 << QSize(321, 241);
    QTest::newRow("clean-sound") << QVariantMap{} << 3.0 << QSize(321, 241);
    QTest::newRow("thumbnail") << QVariantMap{{u"at"_s, u"9"_s}} << 0.0 << QSize(321, 241);
}

void TestMedia::everyToolRuns() {
    if (!m_ffmpeg) {
        QSKIP("FFmpeg is not installed.");
    }
    QFETCH(const QVariantMap, options);
    QFETCH(const double, seconds);
    QFETCH(const QSize, size);
    const QString tool = QString::fromLatin1(QTest::currentDataTag()).section(u' ', 0, 0);
    QList<MediaFile> files{file(u"-a:b, 'c' [d].mkv"_s)};
    if (tool == u"merge") {
        files << file(u"silent.mp4"_s);
    }
    const QString target = at(u"out, [x] " + QString::fromLatin1(QTest::currentDataTag()) +
                              mediaEnding(tool, options, files.constFirst().path));
    const MediaCommand command = mediaCommand(tool, files, options, target);
    QCOMPARE(command.problem, QString());
    bool ok = false;
    run(command.program, command.arguments, ok);
    QVERIFY(ok);
    const MediaInfo made = probe(target);
    if (seconds > 0) {
        QVERIFY2(std::abs(made.seconds - seconds) < 0.25,
                 qPrintable(QString::number(made.seconds)));
        QVERIFY(std::abs(command.seconds - seconds) < 0.25);
    }
    if (size.isValid()) {
        QCOMPARE(made.size, size);
    }
    QCOMPARE(made.audio, tool != u"mute" && tool != u"to-gif" && tool != u"thumbnail");
}

void TestMedia::hitsTheWantedSize() {
    if (!m_ffmpeg) {
        QSKIP("FFmpeg is not installed.");
    }
    const QString target = at(u"small.mp4"_s);
    const MediaCommand command = mediaCommand(u"compress"_s, {file(u"-a:b, 'c' [d].mkv"_s)},
                                              {{u"megabytes"_s, 0.1}}, target);
    bool ok = false;
    run(command.program, command.arguments, ok);
    QVERIFY(ok);
    QVERIFY(QFileInfo(target).size() < 100000);
}

void TestMedia::pdfToolsRun() {
    if (QStandardPaths::findExecutable(u"gs"_s).isEmpty() ||
        QStandardPaths::findExecutable(u"pdfunite"_s).isEmpty()) {
        QSKIP("Ghostscript or Poppler is not installed.");
    }
    bool ok = false;
    const QString pdf = at(u"100% a.pdf"_s);
    run(u"gs"_s,
        {u"-q"_s, u"-dBATCH"_s, u"-dNOPAUSE"_s, u"-sDEVICE=pdfwrite"_s,
         u"-sOutputFile="_s + at(u"100%% a.pdf"_s), u"-c"_s, u"showpage showpage"_s},
        ok);
    QVERIFY(ok);
    const auto make = [&](const QString& tool, int files, const QString& target) {
        const MediaCommand command =
            mediaCommand(tool, QList<MediaFile>(files, {.path = pdf, .info = {}}), {}, target);
        run(command.program, command.arguments, ok);
        return ok;
    };
    QVERIFY(make(u"pdf-merge"_s, 2, at(u"50% joined.pdf"_s)));
    QVERIFY(QFileInfo::exists(at(u"50% joined.pdf"_s)));
    QVERIFY(make(u"pdf-split"_s, 1, at(u"50% page-"_s)));
    QVERIFY(QFileInfo::exists(at(u"50% page-2.pdf"_s)));
    QVERIFY(make(u"pdf-compress"_s, 1, at(u"50% small.pdf"_s)));
    QVERIFY(QFileInfo::exists(at(u"50% small.pdf"_s)));
    QVERIFY(make(u"pdf-images"_s, 1, at(u"50% picture-"_s)));
    QVERIFY(!QDir(m_dir.path()).entryList({u"50% picture-*.png"_s}).isEmpty());
    QVERIFY(make(u"pdf-text"_s, 1, at(u"50% text.txt"_s)));
    QVERIFY(QFileInfo::exists(at(u"50% text.txt"_s)));
}

QJsonObject TestMedia::project() const {
    return {
        {u"width"_s, 320},
        {u"height"_s, 180},
        {u"fps"_s, 25},
        {u"clips"_s,
         QJsonArray{
             QJsonObject{{u"file"_s, at(u"-a:b, 'c' [d].mkv"_s)},
                         {u"sound"_s, true},
                         {u"from"_s, 0.5},
                         {u"to"_s, 2.5},
                         {u"transition"_s, u"fade"_s},
                         {u"transitionLength"_s, 0.5}},
             QJsonObject{{u"file"_s, at(u"silent.mp4"_s)},
                         {u"to"_s, 2},
                         {u"speed"_s, 2},
                         {u"saturation"_s, 0}},
             QJsonObject{{u"file"_s, at(u"red.png"_s)}, {u"image"_s, true}, {u"to"_s, 1.5}}}},
        {u"texts"_s, QJsonArray{QJsonObject{
                         {u"text"_s, u"100% 'it\\s': [ok], é"_s}, {u"to"_s, 2}, {u"box"_s, true}}}},
        {u"pictures"_s,
         QJsonArray{QJsonObject{{u"file"_s, at(u"red.png"_s)}, {u"from"_s, 1}, {u"to"_s, 2}},
                    QJsonObject{{u"file"_s, at(u"-a:b, 'c' [d].mkv"_s)},
                                {u"sound"_s, true},
                                {u"at"_s, 0.5},
                                {u"from"_s, 0.5},
                                {u"to"_s, 2.5},
                                {u"speed"_s, 2},
                                {u"saturation"_s, 0}}}},
        {u"music"_s,
         QJsonArray{QJsonObject{
             {u"file"_s, at(u"music.mp3"_s)}, {u"at"_s, 1}, {u"to"_s, 2}, {u"fade"_s, 0.5}}}}};
}

void TestMedia::putsAProjectRight() {
    const VideoProject read = videoProject(
        {{u"width"_s, 333},
         {u"fps"_s, 9999},
         {u"clips"_s,
          QJsonArray{QJsonObject{{u"file"_s, u"/a"_s},
                                 {u"to"_s, 4},
                                 {u"speed"_s, 100},
                                 {u"transition"_s, u"fade;[x]"_s}},
                     QJsonObject{{u"file"_s, u"/b"_s}, {u"from"_s, 5}, {u"to"_s, 4}}, 7}},
         {u"texts"_s,
          QJsonArray{QJsonObject{{u"text"_s, u"a"_s}, {u"to"_s, 1}, {u"color"_s, u"red:x=1"_s}}}}});
    QCOMPARE(read.size, QSize(332, 1080));
    QCOMPARE(read.fps, 120);
    QCOMPARE(read.clips.size(), 1);
    QCOMPARE(read.clips.constFirst().speed, 4);
    QVERIFY(read.clips.constFirst().transition.isEmpty());
    QCOMPARE(read.texts.constFirst().color, u"#ffffff"_s);
}

void TestMedia::startsInTheMiddle() {
    const VideoProject whole = videoProject(project());
    QCOMPARE(whole.length(), 4.0); // 2 - 0.5 + 1 + 1.5
    QCOMPARE(whole.start(1), 1.5);
    for (const double from : {0.7, 1.5, 1.7, 2.2, 3.0}) {
        const VideoProject rest = startingAt(whole, from);
        QVERIFY2(std::abs(rest.length() - (4.0 - from)) < 0.3, qPrintable(QString::number(from)));
        QCOMPARE(rest.texts.size(), whole.texts.size());
    }
    const VideoProject rest = startingAt(whole, 2.5);
    QCOMPARE(rest.clips.size(), 1);
    QCOMPARE(rest.music.constFirst().from, 1.5);
    QVERIFY(startingAt(whole, 99).length() > 0);
}

void TestMedia::makesAVideo() {
    if (!m_ffmpeg) {
        QSKIP("FFmpeg is not installed.");
    }
    QFile words(at(u"it's, a [text]:1.txt"_s));
    QVERIFY(words.open(QIODevice::WriteOnly));
    VideoProject whole = videoProject(project());
    QVERIFY(splitClip(whole, 0.8)); // A cut before a transition.
    words.write(whole.texts.constFirst().text.toUtf8());
    words.close();
    for (const double from : {0.0, 1.7}) {
        const VideoProject part = startingAt(whole, from);
        const QString target = at(u"video %1.mp4"_s.arg(from));
        bool ok = false;
        run(u"ffmpeg"_s,
            QStringList{u"-nostdin"_s, u"-loglevel"_s, u"error"_s} +
                videoGraph(part, {words.fileName()}) +
                QStringList{u"-map"_s, u"[v]"_s, u"-map"_s, u"[a]"_s, target},
            ok);
        QVERIFY(ok);
        const MediaInfo made = probe(target);
        QVERIFY2(std::abs(made.seconds - part.length()) < 0.2,
                 qPrintable(QString::number(made.seconds)));
        QCOMPARE(made.size, QSize(320, 180));
        QVERIFY(made.audio);
    }
    // One picture shows what the video shows there.
    // shortcut: inside a transition it shows how that begins, until startingAt() can begin halfway.
    const QStringList raw{u"-frames:v"_s, u"1"_s,    u"-f"_s,    u"rawvideo"_s,
                          u"-pix_fmt"_s,  u"bgr0"_s, u"pipe:1"_s};
    for (const double from : {0.0, 0.4, 1.2, 2.2, 3.0}) {
        bool ok = false;
        const QByteArray one = run(
            u"ffmpeg"_s,
            QStringList{u"-nostdin"_s, u"-loglevel"_s, u"error"_s} +
                videoGraph(onePictureAt(whole, from), {words.fileName()}) +
                QStringList{u"-map"_s, u"[v]"_s} + raw +
                QStringList{u"-map"_s, u"[a]"_s, u"-t"_s, u"0.04"_s, u"-f"_s, u"null"_s, u"-"_s},
            ok);
        QVERIFY(ok);
        const QByteArray same =
            run(u"ffmpeg"_s,
                QStringList{u"-nostdin"_s, u"-loglevel"_s, u"error"_s, u"-ss"_s,
                            QString::number(from), u"-i"_s, at(u"video 0.mp4"_s)} +
                    raw,
                ok);
        QVERIFY(ok);
        QCOMPARE(one.size(), 320 * 180 * 4);
        QCOMPARE(one.size(), same.size());
        double apart = 0; // On average, as the video is compressed.
        for (qsizetype i = 0; i < one.size(); ++i) {
            apart += std::abs(static_cast<uchar>(one.at(i)) - static_cast<uchar>(same.at(i)));
        }
        apart /= static_cast<double>(one.size());
        QVERIFY2(apart < 6, qPrintable(u"%1 at %2"_s.arg(apart).arg(from)));
    }
}

void TestMedia::keepsAProject() {
    const QJsonObject once = projectJson(videoProject(project()));
    QCOMPARE(projectJson(videoProject(once)), once);
}

QByteArray TestMedia::pictureAt(const VideoProject& project, double at) const {
    QFile words(this->at(u"words.txt"_s));
    if (!words.open(QIODevice::WriteOnly)) {
        return {};
    }
    words.write("MMMMMMMM");
    words.close();
    bool ok = false;
    const QByteArray picture =
        run(u"ffmpeg"_s,
            QStringList{u"-nostdin"_s, u"-loglevel"_s, u"error"_s} +
                videoGraph(onePictureAt(project, at),
                           QStringList(project.texts.size(), words.fileName())) +
                QStringList{u"-map"_s, u"[v]"_s, u"-frames:v"_s, u"1"_s, u"-f"_s, u"rawvideo"_s,
                            u"-pix_fmt"_s, u"rgb24"_s, u"pipe:1"_s, u"-map"_s, u"[a]"_s, u"-t"_s,
                            u"0.04"_s, u"-f"_s, u"null"_s, u"-"_s},
            ok);
    return ok ? picture : QByteArray();
}

// Each effect on a picture with four colours: what is seen at a time and a place. "r" is red, "k"
// is black, "x" any other colour than the four and black.
void TestMedia::drawsEffects_data() {
    QTest::addColumn<QString>("kind");
    QTest::addColumn<QJsonObject>("values");
    QTest::addColumn<double>("at");
    // Seen at the middles of the four quarters: above left, above right, below left, below right.
    QTest::addColumn<QString>("seen");
    const auto clip = [](const char* name, const QJsonObject& values, double at, const char* seen) {
        QTest::newRow(name) << u"clips"_s << values << at << QString::fromLatin1(seen);
    };
    clip("nothing", {}, 0, "rgbw");
    clip("mirror", {{u"mirror"_s, true}}, 0, "grwb");
    clip("flip", {{u"flip"_s, true}}, 0, "bwrg");
    clip("half around", {{u"turn"_s, 180}}, 0, "wbgr");
    clip("half around and mirrored", {{u"turn"_s, 180}, {u"mirror"_s, true}}, 0, "bwrg");
    clip("right, filled", {{u"turn"_s, 90}, {u"fill"_s, true}}, 0, "brwg");
    clip("left, filled", {{u"turn"_s, 270}, {u"fill"_s, true}}, 0, "gwrb");
    clip("crop", {{u"cropLeft"_s, 0.5}, {u"fill"_s, true}}, 0, "ggww");
    clip("bars", {{u"cropLeft"_s, 0.75}}, 0, "kkkk");
    clip("zoomed", {{u"zoom"_s, 2}, {u"centerX"_s, 0}, {u"centerY"_s, 0}}, 1, "rrrr");
    const QJsonObject across{{u"zoom"_s, 1},       {u"zoomEnd"_s, 2}, {u"centerX"_s, 1},
                             {u"centerXEnd"_s, 1}, {u"centerY"_s, 1}, {u"centerYEnd"_s, 1}};
    clip("zoom at first", across, 0, "rgbw");
    clip("zoom at last", across, 1.9, "wwww");
    clip("fade in at first", {{u"fadeIn"_s, 1}}, 0, "kkkk");
    clip("fade in, over", {{u"fadeIn"_s, 0.5}}, 1, "rgbw");
    clip("fade in, halfway", {{u"fadeIn"_s, 1}}, 0.5, "xxxx");
    clip("fade out, not yet", {{u"fadeOut"_s, 0.5}}, 1, "rgbw");
    clip("fade out, halfway", {{u"fadeOut"_s, 1}}, 1.5, "xxxx");
    clip("grey", {{u"look"_s, u"grey"_s}}, 0, "xxkw"); // Blue is dark.
    clip("odd look", {{u"look"_s, u"grey,[x]"_s}}, 0, "rgbw");
    clip("lost colour table", {{u"lut"_s, u"/none/it's.cube"_s}}, 0, "rgbw");
    for (const char* key : {"temperature", "vignette", "blur", "sharpen"}) {
        QTest::newRow(key) << u"clips"_s << QJsonObject{{QString::fromLatin1(key), 1}} << 1.0
                           << QString();
    }
    for (const char* look : {"noir", "sepia", "vivid", "faded", "vintage", "cinema", "night"}) {
        QTest::newRow(look) << u"clips"_s << QJsonObject{{u"look"_s, QString::fromLatin1(look)}}
                            << 0.0 << QString();
    }
    // Over a black clip and as large.
    const auto over = [](const char* name, QJsonObject values, double at, const char* seen) {
        values.insert(u"width"_s, 1);
        QTest::newRow(name) << u"pictures"_s << values << at << QString::fromLatin1(seen);
    };
    over("over", {}, 0, "rgbw");
    over("see-through", {{u"opacity"_s, 0}}, 0, "kkkk");
    over("half see-through", {{u"opacity"_s, 0.5}}, 0, "xxxx");
    over("green screen", {{u"key"_s, u"#00ff00"_s}}, 0, "rkbw");
    over("blue screen", {{u"key"_s, u"#0000ff"_s}}, 0, "rgkw");
    over("green screen and colours", {{u"key"_s, u"#00ff00"_s}, {u"look"_s, u"grey"_s}}, 0, "xkkw");
    over("over, fade in", {{u"fadeIn"_s, 1}}, 0, "kkkk");
    over("over, faded in", {{u"fadeIn"_s, 0.5}}, 1, "rgbw");
    over("over, fade out", {{u"fadeOut"_s, 1}}, 1.5, "xxxx");
    over("over, zoom", across, 1.9, "wwww");
    over("over, turned", {{u"turn"_s, 180}}, 0, "wbgr");
    for (const char* animation : {"", "fade", "rise", "slide"}) {
        const QByteArray name = QByteArray("text ") + animation;
        QTest::newRow(name.constData())
            << u"texts"_s
            << QJsonObject{{u"animation"_s, QString::fromLatin1(animation)},
                           {u"font"_s, u"DejaVu Sans"_s},
                           {u"bold"_s, true},
                           {u"outline"_s, true},
                           {u"shadow"_s, true},
                           {u"box"_s, true}}
            << 1.0 << QString();
    }
}

void TestMedia::drawsEffects() {
    if (!m_ffmpeg) {
        QSKIP("FFmpeg is not installed.");
    }
    QFETCH(const QString, kind);
    QFETCH(QJsonObject, values);
    QFETCH(const double, at);
    QFETCH(const QString, seen);
    const QJsonObject still{{u"file"_s, this->at(u"four.png"_s)}, {u"image"_s, true}, {u"to"_s, 2}};
    QJsonObject clip = still;
    QJsonObject json{{u"width"_s, 320}, {u"height"_s, 180}, {u"fps"_s, 25}};
    if (kind == u"texts") {
        values.insert(u"text"_s, u"MMMMMMMM"_s);
        values.insert(u"y"_s, 0.5);
        values.insert(u"to"_s, 2);
        json.insert(kind, QJsonArray{values});
    } else {
        for (auto it = still.begin(); it != still.end(); ++it) {
            values.insert(it.key(), it.value());
        }
        values.insert(u"at"_s, 0);
        if (kind == u"clips") {
            clip = values;
        } else {
            clip.insert(u"brightness"_s, -1); // Black.
            clip.insert(u"saturation"_s, 0);
            json.insert(kind, QJsonArray{values});
        }
    }
    json.insert(u"clips"_s, QJsonArray{clip});
    const QByteArray picture = pictureAt(videoProject(json), at);
    QCOMPARE(picture.size(), 320 * 180 * 3);
    if (seen.isEmpty()) { // Only that it does something.
        const QByteArray plain = pictureAt(videoProject({{u"width"_s, 320},
                                                         {u"height"_s, 180},
                                                         {u"fps"_s, 25},
                                                         {u"clips"_s, QJsonArray{still}}}),
                                           at);
        QVERIFY(picture != plain);
        return;
    }
    QString found;
    for (const QPoint& place :
         {QPoint(80, 45), QPoint(240, 45), QPoint(80, 135), QPoint(240, 135)}) {
        const qsizetype offset = ((place.y() * 320LL) + place.x()) * 3;
        int bits = 0;
        bool between = false;
        for (int i = 0; i < 3; ++i) {
            const int value = static_cast<uchar>(picture.at(offset + i));
            bits |= value > 215 ? 1 << i : 0;
            between = between || (value > 40 && value <= 215);
        }
        const QHash<int, QChar> names{{0, u'k'}, {1, u'r'}, {2, u'g'}, {4, u'b'}, {7, u'w'}};
        found += between ? u'x' : names.value(bits, u'x');
    }
    QCOMPARE(found, seen);
}

void TestMedia::makesMusicQuieter() {
    if (!m_ffmpeg) {
        QSKIP("FFmpeg is not installed.");
    }
    // A clip with sound for a second, then one without; the music goes on over both.
    const auto loudness = [this](bool duck, double from, double seconds) {
        const VideoProject project = videoProject(
            {{u"width"_s, 64},
             {u"height"_s, 36},
             {u"clips"_s,
              QJsonArray{
                  QJsonObject{
                      {u"file"_s, at(u"-a:b, 'c' [d].mkv"_s)}, {u"sound"_s, true}, {u"to"_s, 2}},
                  QJsonObject{{u"file"_s, at(u"red.png"_s)}, {u"image"_s, true}, {u"to"_s, 2}}}},
             {u"music"_s, QJsonArray{QJsonObject{{u"file"_s, at(u"music.mp3"_s)},
                                                 {u"to"_s, 4},
                                                 {u"volume"_s, 1},
                                                 {u"duck"_s, duck}}}}});
        bool ok = false;
        // The music has 300 Hz, the clip 440.
        QStringList arguments = videoGraph(project, {});
        arguments.last() +=
            u";[a]lowpass=f=320:p=2,lowpass=f=320:p=2,lowpass=f=320:p=2,"
            "aformat=sample_fmts=s16:sample_rates=48000:channel_layouts=mono[low]"_s;
        const QByteArray sound =
            run(u"ffmpeg"_s,
                QStringList{u"-nostdin"_s, u"-loglevel"_s, u"error"_s} + arguments +
                    QStringList{u"-map"_s, u"[low]"_s, u"-f"_s, u"s16le"_s, u"pipe:1"_s, u"-map"_s,
                                u"[v]"_s, u"-f"_s, u"null"_s, u"-"_s},
                ok);
        const auto bytes = [](double time) { return static_cast<qsizetype>(time * 48000) * 2; };
        const QByteArray peaks =
            soundPeaks(sound.mid(bytes(from), bytes(seconds)), bytes(seconds) / 2);
        return ok && !peaks.isEmpty() ? static_cast<int>(static_cast<uchar>(peaks.at(0))) : -1;
    };
    const int loud = loudness(false, 1, 0.5);
    const int quiet = loudness(true, 1, 0.5);
    QVERIFY2(quiet > 0 && quiet < loud * 0.8, qPrintable(u"%1 and %2"_s.arg(quiet).arg(loud)));
    QVERIFY(std::abs(loudness(true, 3.4, 0.5) - loudness(false, 3.4, 0.5)) < 6); // Back again.
}

void TestMedia::exports_data() {
    QTest::addColumn<QSize>("size");
    QTest::addColumn<bool>("sound");
    const QSize small(160, 90);
    QTest::newRow("mp4") << small << true;
    QTest::newRow("hevc") << small << true;
    QTest::newRow("av1") << small << true;
    QTest::newRow("webm") << small << true;
    QTest::newRow("mov") << small << true;
    QTest::newRow("gif") << small << false;
    QTest::newRow("mp3") << QSize() << true;
}

void TestMedia::exports() {
    if (!m_ffmpeg) {
        QSKIP("FFmpeg is not installed.");
    }
    QFETCH(const QSize, size);
    QFETCH(const bool, sound);
    const QString format = QString::fromLatin1(QTest::currentDataTag());
    const VideoProject small = resized(videoProject(project()), 90);
    const VideoExport as = videoExport(format, u"small"_s);
    const QString target = at(u"export "_s + format + as.ending);
    QStringList arguments = videoGraph(small, {});
    arguments.last() += as.graph;
    bool ok = false;
    run(u"ffmpeg"_s,
        QStringList{u"-nostdin"_s, u"-loglevel"_s, u"error"_s} + arguments + as.arguments +
            QStringList{target},
        ok);
    QVERIFY(ok);
    const MediaInfo made = probe(target);
    QCOMPARE(made.video ? made.size : QSize(), size);
    QCOMPARE(made.audio, sound);
    QVERIFY2(std::abs(made.seconds - small.length()) < 0.25,
             qPrintable(QString::number(made.seconds)));
}

void TestMedia::freezes() {
    VideoProject whole = videoProject(project()); // 2 s, with a fade of 0.5 s, 1 s and 1.5 s.
    freezeClip(whole, 1, u"/still.png"_s, 3);
    QCOMPARE(whole.clips.size(), 5);
    QCOMPARE(whole.clips.at(0).to, 1.5);
    QCOMPARE(whole.clips.at(1).file, u"/still.png"_s);
    QCOMPARE(whole.start(2), 4.0);
    QCOMPARE(whole.clips.at(2).from, 1.5);
    QCOMPARE(whole.clips.at(2).transition, u"fade"_s);
    whole = videoProject(project());
    freezeClip(whole, 0, u"/still.png"_s, 3); // Nothing to split.
    QCOMPARE(whole.clips.size(), 4);
    QCOMPARE(whole.clips.at(0).file, u"/still.png"_s);

    // Both halves of a zoom that is cut go on as the whole did.
    whole = videoProject({{u"clips"_s, QJsonArray{QJsonObject{{u"file"_s, u"/a"_s},
                                                              {u"to"_s, 4},
                                                              {u"zoom"_s, 1},
                                                              {u"zoomEnd"_s, 3},
                                                              {u"fadeIn"_s, 1},
                                                              {u"fadeOut"_s, 1}}}}});
    QVERIFY(splitClip(whole, 1));
    QCOMPARE(whole.clips.at(0).zoomEnd, 1.5);
    QCOMPARE(whole.clips.at(1).zoom, 1.5);
    QCOMPARE(whole.clips.at(1).zoomEnd, 3.0);
    QCOMPARE(whole.clips.at(0).fadeOut, 0.0);
    QCOMPARE(whole.clips.at(1).fadeIn, 0.0);
    QCOMPARE(whole.clips.at(1).fadeOut, 1.0);
}

void TestMedia::cutsAClip() {
    VideoProject whole = videoProject(project());
    QVERIFY(!splitClip(whole, 0.01)); // Too near to the edge.
    QVERIFY(splitClip(whole, 2.0));   // In the second clip, which plays twice as fast.
    QCOMPARE(whole.clips.size(), 4);
    QCOMPARE(whole.clips.at(1).to, 1.0);
    QCOMPARE(whole.clips.at(2).from, 1.0);
    QCOMPARE(whole.clips.at(1).length() + whole.clips.at(2).length(), 1.0);
    // The transition stays at the end of what was cut.
    QVERIFY(splitClip(whole, 0.8));
    QVERIFY(whole.clips.at(0).transition.isEmpty());
    QCOMPARE(whole.clips.at(1).transition, u"fade"_s);
}

void TestMedia::hasTracks() {
    VideoProject whole = videoProject(project());
    // An older project says only when a picture is there; the second one is covered by it.
    QCOMPARE(whole.pictures.at(0).at, 1.0);
    QCOMPARE(whole.pictures.at(0).length(), 1.0);
    QVERIFY(whole.pictures.at(0).image);
    QCOMPARE(whole.pictures.at(1).track, 1);
    QCOMPARE(whole.pictureTracks, 2);

    QVERIFY(!splitItem(whole, u"music"_s, 0, 1.01));
    QVERIFY(splitItem(whole, u"music"_s, 0, 1.5));
    QCOMPARE(whole.music.size(), 2);
    QCOMPARE(whole.music.at(1).at, 1.5);
    QCOMPARE(whole.music.at(1).from, whole.music.at(0).to);
    settle(whole, u"music"_s, 1);
    QCOMPARE(whole.music.at(1).track, 0); // Beside each other they fit on one track.
    whole.music[1].at = 1.2;
    settle(whole, u"music"_s, 1);
    QCOMPARE(whole.music.at(1).track, 1);
    QCOMPARE(whole.musicTracks, 2);
    removeTrack(whole, u"music"_s, 0);
    QCOMPARE(whole.music.size(), 1);
    QCOMPARE(whole.music.at(0).track, 0);
    QCOMPARE(whole.musicTracks, 1);

    // At twice the speed, half a second in the video is a whole one of the file.
    QVERIFY(splitItem(whole, u"pictures"_s, 1, 1.0));
    QCOMPARE(whole.pictures.at(2).from, 1.5);

    QCOMPARE(whole.clipPlace(0), 0);
    QCOMPARE(whole.clipPlace(2.2), 2);
    const VideoClip clip = whole.clips.at(1);
    liftClip(whole, 1, 3, 0);
    QCOMPARE(whole.clips.size(), 2);
    QCOMPARE(whole.pictures.constLast().at, 3.0);
    QCOMPARE(whole.pictures.constLast().speed, clip.speed);
    lowerPicture(whole, whole.pictures.size() - 1, 1);
    QCOMPARE(whole.clips.at(1).file, clip.file);
}

void TestMedia::findsPeaks() {
    const QList<qint16> samples{0, 100, -32768, 5, 256, -128, 0};
    QByteArray bytes(samples.size() * qsizetype{sizeof(qint16)}, '\0');
    std::memcpy(bytes.data(), samples.constData(), static_cast<size_t>(bytes.size()));
    const QByteArray peaks = soundPeaks(bytes, 3);
    QCOMPARE(peaks.size(), 3);
    QCOMPARE(static_cast<uchar>(peaks.at(0)), 255);
    QCOMPARE(static_cast<uchar>(peaks.at(1)), 2);
    QCOMPARE(static_cast<uchar>(peaks.at(2)), 0);
    QVERIFY(soundPeaks({}, 3).isEmpty());
}

void TestMedia::readsSubtitles() {
    const QList<VideoText> texts = subtitleTexts(
        u"1\r\n00:00:01,500 --> 00:00:03,000\r\n<i>One</i>\r\ntwo\r\n\r\n2\r\n00:01:00,000 "
        "--> 00:01:02,250\r\nThree\r\n"_s);
    QCOMPARE(texts.size(), 2);
    QCOMPARE(texts.at(0).text, u"One\ntwo"_s);
    QCOMPARE(texts.at(0).from, 1.5);
    QCOMPARE(texts.at(1).to, 62.25);
    QCOMPARE(subtitleTexts(u"WEBVTT\n\n00:01.000 --> 00:02.000\nHi"_s).size(), 1);
}

QTEST_GUILESS_MAIN(TestMedia)
#include "test_media.moc"
