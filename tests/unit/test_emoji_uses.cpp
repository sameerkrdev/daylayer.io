// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher/emoji_uses.h"

#include <QCoreApplication>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using daylayer::app::codePoints;
using daylayer::app::EmojiUses;
using daylayer::app::frecency;
using daylayer::app::withTone;
using namespace Qt::StringLiterals;

class TestEmojiUses : public QObject {
    Q_OBJECT

    QTemporaryDir m_root;

private slots:
    void initTestCase() {
        QVERIFY(m_root.isValid());
        qputenv("XDG_CONFIG_HOME", m_root.path().toUtf8()); // Not the real user's settings.
        QCoreApplication::setOrganizationName(u"daylayer-test"_s);
        QCoreApplication::setApplicationName(u"daylayer-test"_s);
    }

    static void init() { QSettings().clear(); }

    static void recentBeatsOftenLongAgo() {
        QCOMPARE(frecency(1, 0), 1.0);
        QCOMPARE(frecency(4, 14), 2.0); // Halves every two weeks.
        QVERIFY(frecency(1, 0) > frecency(3, 30));
        QVERIFY(frecency(3, 7) > frecency(1, 0));
        QCOMPARE(frecency(0, 0), 0.0);
    }

    static void ranksPinnedThenMostUsed() {
        const QDateTime now(QDate(2026, 12, 22), QTime(12, 0));
        {
            EmojiUses uses;
            uses.use(u"😀"_s, now.addDays(-30));
            uses.use(u"😀"_s, now.addDays(-30));
            uses.use(u"😀"_s, now.addDays(-30));
            uses.use(u"👍"_s, now);
            uses.use(u"🎉"_s, now.addDays(-1));
            uses.setPinned(u"❤️"_s, true);
            uses.setWords(u"🎉"_s, u" party ship "_s);
        }
        const EmojiUses uses; // Read back from the settings.
        QCOMPARE(uses.frequent(now, 10), QStringList({u"❤️"_s, u"👍"_s, u"🎉"_s, u"😀"_s}));
        QCOMPARE(uses.frequent(now, 2), QStringList({u"❤️"_s, u"👍"_s}));
        QVERIFY(uses.pinned(u"❤️"_s));
        QCOMPARE(uses.words(u"🎉"_s), u"party ship"_s);
        QCOMPARE(uses.score(u"🙂"_s, now), 0.0);
    }

    static void unpinsAndForgetsWords() {
        EmojiUses uses;
        uses.setPinned(u"❤️"_s, true);
        uses.setPinned(u"❤️"_s, false);
        uses.setWords(u"❤️"_s, u"love"_s);
        uses.setWords(u"❤️"_s, u"  "_s);
        QVERIFY(uses.frequent(QDateTime::currentDateTime(), 10).isEmpty());
        QVERIFY(uses.words(u"❤️"_s).isEmpty());
    }

    static void findsAWord() {
        const QStringList lines{u"😸\tgrinning cat\tface smile"_s, u"🐱\tcat face\tpet"_s,
                                u"👍\tthumbs up\tgood yes\ttone"_s, u"∑\tcat sum\tsymbol"_s};
        const auto found = [&lines](const QString& word, int most = 8) {
            QStringList result;
            for (const QVariant& one : daylayer::app::emojiFor(lines, word, most)) {
                result.append(one.toMap().value(u"text"_s).toString());
            }
            return result;
        };
        QCOMPARE(found(u"cat"_s), QStringList({u"🐱"_s, u"😸"_s}));
        QCOMPARE(found(u"cat"_s, 1), QStringList{u"🐱"_s});
        QCOMPARE(found(u"Thumbs_up"_s), QStringList{u"👍"_s});
        QVERIFY(found(u"rinning"_s).isEmpty());
    }

    static void putsTheSkinTone() {
        QCOMPARE(withTone(u"👋"_s, 1), u"👋🏻"_s);
        QCOMPARE(withTone(u"✌️"_s, 5), u"✌🏿"_s); // In place of U+FE0F.
        QCOMPARE(withTone(u"👋"_s, 0), u"👋"_s);
    }

    static void tellsCodePoints() {
        QCOMPARE(codePoints(u"😀"_s), u"U+1F600"_s);
        QCOMPARE(codePoints(u"👋🏻"_s), u"U+1F44B U+1F3FB"_s);
        QCOMPARE(codePoints(u"→"_s), u"U+2192"_s);
        QCOMPARE(codePoints(u"a"_s), u"U+0061"_s);
    }
};

QTEST_GUILESS_MAIN(TestEmojiUses)
#include "test_emoji_uses.moc"
