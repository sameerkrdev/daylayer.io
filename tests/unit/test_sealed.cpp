// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/crypto/sealed.h"

#include <QTest>

using daylayer::core::encryptGcm;
using daylayer::core::newSealKey;
using daylayer::core::seal;
using daylayer::core::unseal;

namespace {

QByteArray hex(const char* text) {
    return QByteArray::fromHex(text);
}

} // namespace

class TestSealed : public QObject {
    Q_OBJECT

private slots:
    // Test case 16 of McGrew and Viega, "The Galois/Counter Mode of Operation (GCM)".
    static void givesTheKnownAnswer() {
        const QByteArray key =
            hex("feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308");
        const QByteArray plain =
            hex("d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
                "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39");
        QCOMPARE(encryptGcm(key, hex("cafebabefacedbaddecaf888"),
                            hex("feedfacedeadbeeffeedfacedeadbeefabaddad2"), plain),
                 hex("522dc1f099567d07f47f37a32a84427d643a8cdcbfe5c0c97598a2bd2555d1aa"
                     "8cb08e48590dbb3da7b08b1056828838c5f61e6393ba7a0abcc9f662"
                     "76fc6ece0f4e1768cddf8853bb2d551b"));
    }

    static void opensWhatItSealed() {
        const QByteArray key = newSealKey();
        for (const QByteArray& plain :
             {QByteArray(), QByteArray("a"), QByteArray("a\0b", 3), QByteArray(100'000, 'x')}) {
            const QByteArray sealed = seal(key, "text", plain);
            const auto opened = unseal(key, "text", sealed);
            QVERIFY(opened.has_value());
            QCOMPARE(*opened, plain);
            QVERIFY(seal(key, "text", plain) != sealed); // Another nonce each time.
        }
    }

    static void refusesEveryChange() {
        const QByteArray key = newSealKey();
        const QByteArray sealed = seal(key, "text", "hello");
        QVERIFY(!unseal(newSealKey(), "text", sealed));
        QVERIFY(!unseal(key, "picture", sealed));
        for (qsizetype at = 0; at < sealed.size(); ++at) {
            QByteArray changed = sealed;
            changed[at] = static_cast<char>(changed.at(at) ^ 1);
            QVERIFY(!unseal(key, "text", changed));
            QVERIFY(!unseal(key, "text", sealed.first(at)));
        }
        QVERIFY(!unseal(key, "text", sealed + 'x'));
    }

    static void refusesWrongKeys() {
        QVERIFY(seal({}, "text", "hello").isEmpty());
        QVERIFY(seal(QByteArray(16, 'k'), "text", "hello").isEmpty());
        QVERIFY(!unseal({}, "text", seal(newSealKey(), "text", "hello")));
    }
};

QTEST_GUILESS_MAIN(TestSealed)
#include "test_sealed.moc"
