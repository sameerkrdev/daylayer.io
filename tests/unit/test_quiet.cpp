// SPDX-License-Identifier: GPL-3.0-or-later
// What happens to other sound around a dictation (AI-200 to AI-202).
#include "core/dictation/quiet.h"

#include <QTest>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

Stream playing(int id, const QString& app, int volume) {
    return {.id = id,
            .app = app,
            .appId = {},
            .title = {},
            .playing = true,
            .running = true,
            .volume = volume,
            .processes = {}};
}

} // namespace

class TestQuiet : public QObject {
    Q_OBJECT

private slots:
    static void theFirstThatIsThere() {
        QCOMPARE(firstMicrophone({u"a"_s, u"b"_s}, {u"c"_s, u"b"_s}), u"b"_s);
        QCOMPARE(firstMicrophone({u"a"_s}, {u"c"_s}), QString());
        QCOMPARE(firstMicrophone({}, {u"c"_s}), QString());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void downAndUpAgain() {
        Stream muted = playing(3, u"Muted"_s, 80);
        muted.muted = true;
        Stream paused = playing(4, u"Paused"_s, 80);
        paused.running = false;
        const QList<Stream> before{playing(1, u"Player"_s, 100), playing(2, u"Tab"_s, 50), muted,
                                   paused, playing(5, u"pw-play"_s, 100)};
        const QList<Quieted> down = quieted(before, 20, {});
        QCOMPARE(down, (QList<Quieted>{{.id = 1, .app = u"Player"_s, .before = 100, .now = 20},
                                       {.id = 2, .app = u"Tab"_s, .before = 50, .now = 10}}));
        QCOMPARE(quietedIn(quietedText(down)), down);
        QVERIFY(quietedText({}).isEmpty());
        QVERIFY(quietedIn(u"nonsense"_s).isEmpty());

        // The song changed, and the user turned the other one up.
        const Restored up = restored(down, {playing(9, u"Player"_s, 21), playing(2, u"Tab"_s, 70)});
        QCOMPARE(up.volumes, (QList<std::pair<int, int>>{{9, 100}}));
        QVERIFY(up.left.isEmpty());
        // Another app that got the number of a stream that ended is not touched.
        const Restored gone = restored(down, {playing(1, u"Game"_s, 20)});
        QVERIFY(gone.volumes.isEmpty());
        QCOMPARE(gone.left, down);
    }

    static void whatIsStillDownDoesNotGoFurther() {
        const QList<Quieted> old{{.id = 1, .app = u"Player"_s, .before = 100, .now = 20}};
        const QList<Quieted> down = quieted({playing(1, u"Player"_s, 20)}, 20, old);
        QCOMPARE(down, old);
    }

    static void theSoundIsAWavFile() {
        const QByteArray sound = dictationSound(true);
        QVERIFY(sound.startsWith("RIFF"));
        QCOMPARE(sound.mid(8, 8), QByteArray("WAVEfmt "));
        QCOMPARE(sound.size(), 44 + (2 * 2 * 3840));
        QVERIFY(sound != dictationSound(false));
    }
};

QTEST_GUILESS_MAIN(TestQuiet)
#include "test_quiet.moc"
