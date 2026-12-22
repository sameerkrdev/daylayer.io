// SPDX-License-Identifier: GPL-3.0-or-later
// The media tools and the video editor's graph. Where FFmpeg is installed, both really run it.
#include "core/media/media_info.h"
#include "core/media/timeline.h"
#include "core/media/tools.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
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
    void readsProgress();
    void everyToolRuns_data();
    void everyToolRuns();
    void hitsTheWantedSize();
    void pdfToolsRun();
    void putsAProjectRight();
    void startsInTheMiddle();
    void makesAVideo();
    void keepsAProject();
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

void TestMedia::readsProgress() {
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
