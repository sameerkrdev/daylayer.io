// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/offline_translation.h"
#include "core/dictation/dictation.h"
#include "core/programs/install_hint.h"
#include "core/vision/picture_text.h"

#include <QTest>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

class TestLocalTools : public QObject {
    Q_OBJECT

private slots:
    void languages() {
        const QStringList installed = installedLanguages(
            u"List of available tesseract languages (4):\nchi_sim\ndeu\neng\nosd\nscript/Latin\n"_s);
        QCOMPARE(installed, QStringList({u"chi_sim"_s, u"deu"_s, u"eng"_s}));
        QCOMPARE(readingLanguages(u"deu+xyz"_s, installed, u"fra"_s), QStringList{u"deu"_s});
        QCOMPARE(readingLanguages({}, installed, u"deu"_s), QStringList({u"deu"_s, u"eng"_s}));
        QCOMPARE(readingLanguages({}, {u"fra"_s}, u"deu"_s), QStringList{u"fra"_s});
        QVERIFY(readingLanguages(u"deu"_s, {}, u"deu"_s).isEmpty());
        QCOMPARE(textLanguageName(u"deu"_s), u"German"_s);
        QCOMPARE(textLanguageName(u"chi_sim"_s), u"Chinese (simplified)"_s);
        QCOMPARE(textLanguageName(u"zzz"_s), u"zzz"_s);
    }
    void reading() {
        QCOMPARE(cleanReading(u"one  \ntwo\n\n\n\nthree\n\f"_s), u"one\ntwo\n\nthree"_s);
        QCOMPARE(wordCount(u" one\ntwo  three "_s), 3);
        QCOMPARE(wordCount({}), 0);
    }
    void codes() {
        const QByteArray xml =
            "<barcodes xmlns='http://zbar.sourceforge.net/2008/barcode'>\n<source href='png:-'>\n"
            "<index num='0'>\n"
            "<symbol type='QR-Code' quality='1' "
            "orientation='UP'><data><![CDATA[https://a.io/?x=1&y=2]]>"
            "</data></symbol>\n"
            "<symbol type='QR-Code' "
            "quality='1'><data><![CDATA[https://a.io/?x=1&y=2]]></data></symbol>\n"
            "<symbol type='EAN-13' quality='9'><data format='base64' "
            "length='4'>MTIz</data></symbol>\n"
            "</index>\n</source>\n</barcodes>\n";
        const QList<PictureCode> found = readCodes(xml);
        QCOMPARE(found.size(), 2);
        QCOMPARE(found.at(0).kind, u"QR-Code"_s);
        QCOMPARE(found.at(0).text, u"https://a.io/?x=1&y=2"_s);
        QCOMPARE(found.at(1).text, u"123"_s);
        QVERIFY(readCodes({}).isEmpty());
        QVERIFY(readCodes("<barcodes><symbol type='x'><data>").isEmpty());
    }
    void links() {
        QVERIFY(codeLink(u"https://a.io/b"_s).isValid());
        QVERIFY(!codeLink(u"file:///etc/passwd"_s).isValid());
        QVERIFY(!codeLink(u"javascript:alert(1)"_s).isValid());
        QVERIFY(!codeLink(u"WIFI:S:home;T:WPA;P:secret;;"_s).isValid());
        QVERIFY(!codeLink(u"https://"_s).isValid());
    }
    void installHints() {
        const QString ubuntu = u"NAME=\"Ubuntu\"\nID=ubuntu\nID_LIKE=debian\n"_s;
        QCOMPARE(installCommand(u"tesseract"_s, ubuntu), u"sudo apt install tesseract-ocr"_s);
        QCOMPARE(installCommand(u"zbarimg"_s, u"ID=fedora\n"_s), u"sudo dnf install zbar"_s);
        QVERIFY(installCommand(u"whisper-cli"_s, u"ID=arch\n"_s).isEmpty());
        QVERIFY(installCommand(u"zbarimg"_s, u"ID=nixos\n"_s).isEmpty());
        QVERIFY(installCommand(u"other"_s, ubuntu).isEmpty());
        QCOMPARE(installCommand(u"pdftotext"_s, ubuntu), u"sudo apt install poppler-utils"_s);
        QCOMPARE(installCommand(u"ffmpeg"_s, ubuntu), u"sudo apt install ffmpeg"_s);
        QCOMPARE(installCommand(u"gs"_s, u"ID=arch\n"_s), u"sudo pacman -S ghostscript"_s);
        QCOMPARE(installCommand(u"argos-translate"_s, {}), u"pipx install argostranslate"_s);
    }
    static void translatesHere() {
        const QStringList pairs =
            offlinePairs("translate-en_de\ntranslate-fr_en\nsomething else\ntranslate-en_zh\n");
        QCOMPARE(pairs, QStringList({u"en>de"_s, u"fr>en"_s, u"en>zh"_s}));
        QVERIFY(translatesOffline(pairs, u"en"_s, u"de"_s));
        QVERIFY(translatesOffline(pairs, u"fr"_s, u"zh-CN"_s)); // Through English.
        QVERIFY(!translatesOffline(pairs, u"de"_s, u"en"_s));
        const QStringList command = offlineTranslation(u"en"_s, u"zh-CN"_s);
        QVERIFY(command.contains(u"HTTPS_PROXY=http://127.0.0.1:9"_s));
        QCOMPARE(command.last(5), QStringList({u"argos-translate"_s, u"--from-lang"_s, u"en"_s,
                                               u"--to-lang"_s, u"zh"_s}));
        QCOMPARE(offlineInstall(u"fr"_s, u"de"_s),
                 u"argospm update && argospm install translate-fr_en && "
                 "argospm install translate-en_de"_s);
    }
    void tidy_data() {
        QTest::addColumn<QString>("said");
        QTest::addColumn<QString>("language");
        QTest::addColumn<QString>("tidied");
        QTest::newRow("start") << u" Um, so I think it is, uh, fine."_s << u"en"_s
                               << u"So I think it is fine."_s;
        QTest::newRow("sentences")
            << u"One. Uh, two?  um three ."_s << u"en"_s << u"One. Two? Three."_s;
        QTest::newRow("several") << u"Um, uh, hello"_s << u"en"_s << u"Hello"_s;
        QTest::newRow("a German word")
            << u"es geht um ähm Geld"_s << u"de"_s << u"Es geht um Geld"_s;
        QTest::newRow("any language") << u"um uh acht"_s << u"auto"_s << u"Um acht"_s;
        QTest::newRow("uh-huh") << u"uh-huh, the album"_s << u"en"_s << u"Uh-huh, the album"_s;
        QTest::newRow("notes") << u"[BLANK_AUDIO] hi (soft music)\n there (really)"_s << u"en"_s
                               << u"Hi there (really)"_s;
        QTest::newRow("I") << u"then i said i'm here, i.e. now"_s << u"en"_s
                           << u"Then I said I'm here, i.e. now"_s;
        QTest::newRow("own words")
            << u"open daylayer and pipe wire"_s << u"en"_s << u"Open Daylayer and pipe wire"_s;
        QTest::newRow("own word first") << u"qml is fun"_s << u"en"_s << u"QML is fun"_s;
        QTest::newRow("French") << u"Ça va ?"_s << u"fr"_s << u"Ça va ?"_s;
        QTest::newRow("only noise") << u" [Music] uh "_s << u"en"_s << QString();
    }
    void tidy() {
        QFETCH(const QString, said);
        QFETCH(const QString, language);
        QFETCH(const QString, tidied);
        QCOMPARE(tidySpeech(said, language, {u"Daylayer"_s, u"QML"_s}), tidied);
    }
    void whisperArguments() {
        const Transcription what{.model = u"/m/base.bin"_s,
                                 .sound = u"/run/speech.wav"_s,
                                 .folder = u"/run"_s,
                                 .language = u"auto"_s,
                                 .words = u"Daylayer\n\n QML \nQML"_s};
        const QStringList cpp = speechArguments(SpeechProgram::WhisperCpp, what);
        QCOMPARE(cpp.last(), u"Daylayer, QML"_s);
        QCOMPARE(cpp.at(cpp.indexOf(u"--language"_s) + 1), u"auto"_s);
        QVERIFY(!cpp.contains(u"--output-srt"_s));
        Transcription film = what;
        film.subtitles = true;
        QVERIFY(speechArguments(SpeechProgram::WhisperCpp, film).contains(u"--output-srt"_s));
        const QStringList python = speechArguments(SpeechProgram::Whisper, what);
        QCOMPARE(python.first(), what.sound);
        QVERIFY(!python.contains(u"--language"_s));
        QCOMPARE(python.last(), u"--initial_prompt=Daylayer, QML"_s);
        const QStringList tiny = speechArguments(SpeechProgram::TinyAsr, {.model = u"/m/a.gz"_s,
                                                                          .finder = u"/m/v.gz"_s,
                                                                          .sound = what.sound,
                                                                          .folder = {},
                                                                          .language = u"zh"_s,
                                                                          .words = what.words});
        QCOMPARE(tiny.first(2), QStringList({u"transcribe"_s, what.sound}));
        QVERIFY(tiny.contains(u"--offline"_s)); // It never downloads one by itself.
        QCOMPARE(tiny.at(tiny.indexOf(u"--vad"_s) + 1), u"/m/v.gz"_s);
        QCOMPARE(tiny.at(tiny.indexOf(u"--language"_s) + 1), u"zh-Hans"_s);
    }
    void models() {
        for (const SpeechModel& model : speechModels()) {
            QVERIFY(model.url.startsWith(u"https://"));
            QCOMPARE(model.sha256.size(), 64);
            QVERIFY(model.size > 0);
            for (const QString& language : model.languages) {
                QVERIFY2(speechLanguages().contains(language), qPrintable(language));
            }
        }
        QVERIFY(speechFinder().url.endsWith(u"/silero_vad.onnx.gz"));
        SpeechModel hindi;
        hindi.languages = QStringList{u"hi"_s, u"mr"_s};
        QCOMPARE(speechLanguage(hindi, u"mr"_s), u"mr"_s);
        QCOMPARE(speechLanguage(hindi, u"auto"_s), u"hi"_s);
        QCOMPARE(speechLanguage({}, u"auto"_s), u"auto"_s);
    }
    void level() {
        const auto loud = [](qint16 value) {
            QByteArray samples;
            for (int i = 0; i < 1000; ++i) { // Little-endian, as pw-record writes them.
                samples.append(static_cast<char>(value & 0xff));
                samples.append(static_cast<char>(value >> 8));
            }
            return soundLevel(samples);
        };
        QCOMPARE(soundLevel({}), 0.0);
        QCOMPARE(loud(0), 0.0);
        QCOMPARE(loud(32767), 1.0);
        QVERIFY(loud(300) > 0.2 && loud(300) < 0.5);
    }
    void cutsWhereItIsQuiet() {
        constexpr qsizetype kSecond = 32000; // Bytes.
        QByteArray speech(4 * kSecond, '\x20');
        speech.replace(kSecond / 2, kSecond / 2, QByteArray(kSecond / 2, '\0')); // Too early.
        speech.replace(2 * kSecond, kSecond / 2, QByteArray(kSecond / 2, '\0'));
        const qsizetype cut = quietSpot(speech, kSecond + 1);
        QVERIFY(cut > 2 * kSecond && cut < 5 * kSecond / 2);
        QCOMPARE(cut % 2, 0);                                 // Whole samples.
        QCOMPARE(quietSpot(QByteArray(100, '\x20'), 0), 100); // Nothing to choose from.
    }
};

QTEST_APPLESS_MAIN(TestLocalTools)
#include "test_local_tools.moc"
