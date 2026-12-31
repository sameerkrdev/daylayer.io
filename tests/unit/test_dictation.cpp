// SPDX-License-Identifier: GPL-3.0-or-later
#include "dictation/dictation.h"
#include "dictation/dictation_history.h"
#include "speech_models.h"
#include "stub_programs.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>

using daylayer::app::Dictation;
using daylayer::app::DictationHistory;
using daylayer::app::SpeechModels;
using daylayer::core::SpeechModel;
using daylayer::core::SpeechProgram;
using State = Dictation::State;
using namespace Qt::StringLiterals;

namespace {

// The last argument is the file. 44 bytes of header, then a tone (or silence) until SIGTERM.
constexpr const char* kLoud = R"(
for file; do :; done
trap 'exit 0' TERM
{ head -c 44 /dev/zero; head -c 64000 /dev/urandom; } > "$file"
while :; do sleep 0.05; done
)";
constexpr const char* kSilent = R"(
for file; do :; done
trap 'exit 0' TERM
head -c 64044 /dev/zero > "$file"
while :; do sleep 0.05; done
)";
constexpr const char* kDevices = R"(
echo '[{"id":7,"info":{"props":{"media.class":"Audio/Source","node.name":"other"}}},'
echo '{"id":8,"info":{"props":{"media.class":"Audio/Source","node.name":"built-in"}}}]'
)";
constexpr const char* kWhisper = "echo ' Um, hello'; echo 'daylayer.'\n";

QString soundFolder() {
    return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) +
           u"/daylayer-dictation"_s;
}

QString data(const QString& name) {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/daylayer/"_s +
           name;
}

void set(const QString& key, const QVariant& value) {
    QSettings().setValue(u"preferences/"_s + key, value);
}

// A file of the model's size, without its content.
void pretendModel(const QString& id) {
    QList<SpeechModel> all = daylayer::core::speechModels();
    all << daylayer::core::speechFinder();
    for (const SpeechModel& model : std::as_const(all)) {
        if (model.id == id && model.program != SpeechProgram::Whisper) {
            QDir().mkpath(data(u"models"_s));
            QFile file(data(u"models/"_s + model.file));
            QVERIFY(file.open(QIODevice::WriteOnly));
            QVERIFY(file.resize(model.size)); // Sparse.
        }
    }
}

} // namespace

class TestDictation : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(u"daylayer-test-dictation"_s);
        QSettings().clear();
        QDir(data(u"models"_s)).removeRecursively();
        set(u"dictationLanguage"_s, u"en"_s);
        set(u"dictationVocabulary"_s, u"Daylayer"_s);
        set(u"dictationModel"_s, u"tiny"_s);
    }
    void cleanupTestCase() {
        QDir(data(u"models"_s)).removeRecursively();
        QSettings().clear();
    }
    void whatIsMissing() {
        m_programs.only();
        QCOMPARE(Dictation::missing(), u"pw-record"_s);
        m_programs.add(u"pw-record"_s, kLoud);
        QCOMPARE(Dictation::missing(), u"whisper-cli"_s);
        m_programs.add(u"whisper-cli"_s, kWhisper);
        QCOMPARE(Dictation::missing(), u"model"_s);
        pretendModel(u"tiny"_s);
        QCOMPARE(Dictation::missing(), QString());
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void speaks() {
        const StubPrograms fresh;
        fresh.add(u"pw-record"_s, kLoud);
        fresh.add(u"whisper-cli"_s, kWhisper);
        Dictation dictation;
        QString text;
        dictation.start([&text](const QString& result) { text = result; });
        QCOMPARE(dictation.state(), State::Recording);
        QCOMPARE(QFile::permissions(soundFolder()) &
                     (QFileDevice::ReadGroup | QFileDevice::ReadOther | QFileDevice::ExeOther),
                 QFileDevice::Permissions());
        QTRY_VERIFY(dictation.level() > 0.5);
        dictation.finish();
        QCOMPARE(dictation.state(), State::Transcribing);
        QTRY_COMPARE(text, u"Hello Daylayer."_s);
        QCOMPARE(dictation.state(), State::Idle);
        QVERIFY(!QFile::exists(soundFolder())); // The sound is gone.
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void showsTheWordsMeanwhile() {
        const StubPrograms fresh;
        fresh.add(u"pw-record"_s, kLoud);
        // Quick looks say something else than the whole.
        fresh.add(u"whisper-cli"_s, "case \"$*\" in *live.wav*--audio-ctx*) echo ' um, so far';; "
                                    "*) echo 'the whole';; esac\n");
        Dictation dictation;
        QString text;
        dictation.start([&text](const QString& result) { text = result; });
        QTRY_COMPARE(dictation.liveText(), u"So far"_s);
        QCOMPARE(dictation.state(), State::Recording);
        QVERIFY(text.isEmpty());
        dictation.finish();
        QTRY_COMPARE(text, u"The whole"_s);
        QVERIFY(dictation.liveText().isEmpty());

        set(u"dictationLive"_s, false);
        dictation.start([](const QString&) {});
        QTRY_VERIFY(dictation.level() > 0);
        QTest::qWait(400);
        QVERIFY(!QFile::exists(soundFolder() + u"/live.wav"_s));
        dictation.cancel();
        QSettings().remove(u"preferences/dictationLive"_s);
    }
    // Whisper looks at 14 seconds at the most; the words before them must not get lost.
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void keepsTheWordsOfALongTalk() {
        const StubPrograms fresh;
        // Sixteen seconds, all at once.
        fresh.add(u"pw-record"_s,
                  "for file; do :; done\nhead -c 512044 /dev/zero | tr '\\0' '\\100' > \"$file\"\n"
                  "trap 'exit 0' TERM\nwhile :; do sleep 0.05; done\n");
        // Next to the sound, wherever that is: the runtime folder is not always set.
        fresh.add(u"whisper-cli"_s,
                  "for a; do case \"$a\" in */live.wav) d=${a%/*}/count;; esac; done; "
                  "n=$(cat \"$d\" "
                  "2>/dev/null || echo 0); n=$((n+1))\n"
                  "echo $n > \"$d\"; echo \"part$n\"\n");
        Dictation dictation;
        dictation.start([](const QString&) {});
        QTRY_VERIFY(dictation.liveText().startsWith(u"Part1 part2"_s));
        dictation.cancel();
        QVERIFY(dictation.liveText().isEmpty());
    }
    // A slow look must not hold up the end, nor bring words back after it.
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void finishesDuringALook() {
        const StubPrograms fresh;
        fresh.add(u"pw-record"_s, kLoud);
        fresh.add(u"whisper-cli"_s,
                  "case \"$*\" in *live.wav*) exec sleep 5;; *) echo 'the whole';; esac\n");
        Dictation dictation;
        QString text;
        dictation.start([&text](const QString& result) { text = result; });
        QTRY_VERIFY(QFile::exists(soundFolder() + u"/live.wav"_s));
        dictation.finish();
        QTRY_COMPARE_WITH_TIMEOUT(text, u"The whole"_s, 3000);
        QVERIFY(!QFile::exists(soundFolder()));
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void rewrites() {
        const StubPrograms fresh;
        fresh.add(u"pw-record"_s, kLoud);
        fresh.add(u"whisper-cli"_s, kWhisper);
        Dictation dictation;
        dictation.setRewriter(
            [](const QString& text, const std::function<void(const QString&)>& done) {
                done(text.toUpper());
            });
        QString text;
        dictation.start([&text](const QString& result) { text = result; });
        QTRY_VERIFY(dictation.level() > 0);
        dictation.finish();
        QTRY_COMPARE(text, u"HELLO DAYLAYER."_s);
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void silence() {
        const StubPrograms fresh;
        fresh.add(u"pw-record"_s, kSilent);
        fresh.add(u"whisper-cli"_s, kWhisper);
        Dictation dictation;
        const QSignalSpy failed(&dictation, &Dictation::failed);
        dictation.start([](const QString&) { QFAIL("nothing was said"); });
        QTRY_VERIFY(QFile::exists(soundFolder() + u"/speech.wav"_s));
        dictation.finish();
        QTRY_COMPARE(failed.size(), 1);
        QCOMPARE(dictation.state(), State::Idle);
        QVERIFY(!QFile::exists(soundFolder()));
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void cancels() {
        const StubPrograms fresh;
        fresh.add(u"pw-record"_s, kLoud);
        fresh.add(u"whisper-cli"_s, "sleep 5\n");
        Dictation dictation;
        const QSignalSpy failed(&dictation, &Dictation::failed);
        const auto never = [](const QString&) { QFAIL("it was cancelled"); };
        dictation.start(never);
        dictation.cancel();
        QCOMPARE(dictation.state(), State::Idle);
        QVERIFY(!QFile::exists(soundFolder()));

        dictation.start(never); // And while it is written down.
        QTRY_VERIFY(dictation.level() > 0);
        dictation.finish();
        QTest::qWait(300);
        dictation.cancel();
        QCOMPARE(dictation.state(), State::Idle);
        QVERIFY(!QFile::exists(soundFolder()));
        QCOMPARE(failed.size(), 0);
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void theFirstMicrophoneThatIsThere() {
        const StubPrograms fresh;
        fresh.add(u"pw-dump"_s, kDevices);
        fresh.add(u"pw-record"_s,
                  // NOLINTNEXTLINE(modernize-raw-string-literal): moc loses the class with one.
                  "echo \"$@\" > \"" + fresh.path(u"said"_s).toUtf8() + "\"\n" + kLoud);
        fresh.add(u"whisper-cli"_s, kWhisper);
        set(u"dictationMicrophones"_s, u"gone\nbuilt-in\nother"_s);
        Dictation dictation;
        QString text;
        dictation.start([&text](const QString& result) { text = result; });
        QCOMPARE(dictation.state(), State::Recording);
        QTRY_VERIFY(dictation.level() > 0);
        dictation.finish();
        QTRY_COMPARE(text, u"Hello Daylayer."_s);
        QFile said(fresh.path(u"said"_s));
        QVERIFY(said.open(QIODevice::ReadOnly));
        QVERIFY(said.readAll().contains("--target built-in "));
        QSettings().remove(u"preferences/dictationMicrophones"_s);
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void finishedBeforeItRecords() {
        const StubPrograms fresh;
        fresh.add(u"pw-dump"_s, "exec sleep 5\n");
        fresh.add(u"pw-record"_s, kLoud);
        set(u"dictationMicrophones"_s, u"one\ntwo"_s);
        Dictation dictation;
        const QSignalSpy failed(&dictation, &Dictation::failed);
        dictation.start([](const QString&) { QFAIL("nothing was said"); });
        dictation.finish();
        QTRY_COMPARE(failed.size(), 1);
        QCOMPARE(dictation.state(), State::Idle);
        QSettings().remove(u"preferences/dictationMicrophones"_s);
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void usesTheChosenModel() {
        const StubPrograms fresh;
        fresh.add(u"pw-record"_s, kLoud);
        fresh.add(u"whisper-cli"_s, "echo whisper with $2\n");
        const auto put = [](const QString& id) { set(u"dictationModel"_s, id); };
        put(u"tinyasr-hi-mr-ur"_s);
        QCOMPARE(Dictation::missing(), u"tinyasr"_s);
        fresh.add(u"tinyasr"_s, "[ \"$1\" = transcribe ] && echo tiny language ${9}\n");
        QCOMPARE(Dictation::missing(), u"model"_s);
        pretendModel(u"tinyasr-hi-mr-ur"_s);
        QCOMPARE(Dictation::missing(), u"model"_s); // Not without what finds the speech.
        pretendModel(u"tinyasr-silero_vad"_s);
        QCOMPARE(Dictation::missing(), QString());
        QCOMPARE(SpeechModels::program(), u"tinyasr"_s);

        Dictation dictation;
        QString text;
        const auto said = [&] {
            text.clear();
            dictation.start([&](const QString& words) { text = words; });
            (void)QTest::qWaitFor([&] { return dictation.level() > 0; }, 5000);
            dictation.finish();
            return QTest::qWaitFor([&] { return !text.isEmpty(); }, 5000);
        };
        QVERIFY(said());
        QCOMPARE(text, u"Tiny language hi"_s);

        const QString own = m_programs.path(u"own.bin"_s); // A file of the user's.
        put(own);
        QCOMPARE(Dictation::missing(), u"model"_s);
        QFile file(own);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(Dictation::missing(), QString());
        QVERIFY(said());
        QVERIFY2(text.endsWith(u"own.bin"), qPrintable(text));
        put(u"base"_s);
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void microphoneFails() {
        const StubPrograms fresh;
        fresh.add(u"pw-record"_s, "exit 1\n");
        Dictation dictation;
        const QSignalSpy failed(&dictation, &Dictation::failed);
        dictation.start([](const QString&) {});
        QTRY_COMPARE(failed.size(), 1);
        QCOMPARE(dictation.state(), State::Idle);
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void downloads() {
        const QByteArray content(100'000, 'm');
        const QString source = m_programs.path(u"model"_s);
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content);
        file.close();
        SpeechModel model{
            .id = u"test"_s,
            .program = SpeechProgram::WhisperCpp,
            .file = u"test.bin"_s,
            .url = QUrl::fromLocalFile(source).toString(),
            .size = content.size(),
            .sha256 = QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex()};
        const QString target = data(u"models/test.bin"_s);

        SpeechModels models;
        models.downloadModel(model);
        QCOMPARE(models.downloading(), u"test"_s);
        QTRY_COMPARE(models.downloading(), QString());
        QCOMPARE(models.problem(), QString());
        QCOMPARE(QFileInfo(target).size(), content.size());
        QFile::remove(target);

        model.sha256[0] = model.sha256.at(0) == '0' ? '1' : '0'; // Not what was published.
        models.downloadModel(model);
        QTRY_COMPARE(models.downloading(), QString());
        QVERIFY(!models.problem().isEmpty());
        QVERIFY(!QFile::exists(target));
        QVERIFY(!QFile::exists(target + u".part"_s));

        model.size = 10; // Longer than it should be.
        models.downloadModel(model);
        QTRY_COMPARE(models.downloading(), QString());
        QVERIFY(!models.problem().isEmpty());
        QVERIFY(!QFile::exists(target));
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void asksForRewriting() {
        using namespace daylayer::core;
        const QString styles = u"Slack: short: no full stop\norg.gnome.Geary: formal\nbad line"_s;
        QCOMPARE(dictationStyle(styles, u"slack"_s, u"com.slack.desktop"_s),
                 u"short: no full stop"_s);
        QCOMPARE(dictationStyle(styles, u"Mail"_s, u"org.gnome.Geary.desktop"_s), u"formal"_s);
        QVERIFY(dictationStyle(styles, u"Files"_s, {}).isEmpty());
        const QString prompt = rewritingPrompt({.strong = false,
                                                .instructions = u"British spelling"_s,
                                                .style = u"formal"_s,
                                                .words = {u"Daylayer"_s}},
                                               u"hello"_s);
        for (const QString& part : {u"British spelling"_s, u"formal"_s, u"Daylayer"_s}) {
            QVERIFY(prompt.contains(part));
        }
        QVERIFY(prompt.endsWith(u"hello"_s));
        QCOMPARE(rewritten(u" Hello. \n"_s, u"hello"_s), u"Hello."_s);
        QCOMPARE(rewritten({}, u"hello"_s), u"hello"_s);
        QCOMPARE(rewritten(QString(1000, u'x'), u"hello"_s), u"hello"_s);
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void history() {
        DictationHistory off;
        off.add(u"one"_s, 5);
        off.add(u"two"_s, 5);
        QCOMPARE(off.entries().size(), 1); // Only the last, in memory.
        QVERIFY(!QFile::exists(data(u"dictations.json"_s)));
        QVERIFY(DictationHistory::statistics().isEmpty());

        set(u"dictationHistory"_s, true);
        DictationHistory history;
        history.add(u"one and two"_s, 30);
        history.add(u"two"_s, 30);
        QCOMPARE(QFile::permissions(data(u"dictations.json"_s)) &
                     (QFileDevice::ReadGroup | QFileDevice::ReadOther),
                 QFileDevice::Permissions());
        DictationHistory later;
        QCOMPARE(later.entries().size(), 2);
        QCOMPARE(later.entries().at(0).text, u"two"_s);
        later.remove(later.entries().at(0));
        QCOMPARE(DictationHistory().entries().size(), 1);
        QCOMPARE(DictationHistory::statistics(), u"4 words in 1 minutes, 4 a minute"_s);
        later.clear();
        QVERIFY(DictationHistory::statistics().isEmpty());
        QVERIFY(!QFile::exists(data(u"dictations.json"_s)));
    }

private: // NOLINT(readability-redundant-access-specifiers): moc needs it after the slots.
    StubPrograms m_programs;
};

QTEST_GUILESS_MAIN(TestDictation)
#include "test_dictation.moc"
