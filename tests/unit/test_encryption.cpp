// SPDX-License-Identifier: GPL-3.0-or-later
#include "encryption.h"

#include <QTest>

using namespace daylayer::app;
using namespace Qt::StringLiterals;

class TestEncryption : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        if (!encryption::available()) {
            QSKIP("gpg is not installed");
        }
    }

    void opensWithThePassphraseOnly() {
        const QByteArray data = "{\"a\": \"\n\u20AC\"}" + QByteArray(300'000, 'x');
        const encryption::Result locked = encryption::lock(data, u"correct hörse"_s);
        QCOMPARE(locked.error, QString());
        QVERIFY(!locked.data.isEmpty());
        QVERIFY(!locked.data.contains("xxxx"));
        QCOMPARE(encryption::unlock(locked.data, u"correct hörse"_s).data, data);
        const encryption::Result wrong = encryption::unlock(locked.data, u"another one"_s);
        QVERIFY(!wrong.error.isEmpty());
        QVERIFY(wrong.data.isEmpty());
    }

    void refusesAChangedFile() {
        QByteArray data = encryption::lock("some text that is long enough", u"passphrase"_s).data;
        const qsizetype middle = data.size() / 2;
        data[middle] = static_cast<char>(data.at(middle) ^ 1);
        const encryption::Result changed = encryption::unlock(data, u"passphrase"_s);
        QVERIFY(!changed.error.isEmpty());
        QVERIFY(changed.data.isEmpty());
        QVERIFY(!encryption::unlock("not encrypted", u"passphrase"_s).error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestEncryption)
#include "test_encryption.moc"
