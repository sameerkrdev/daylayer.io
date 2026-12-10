// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ipc/request.h"

#include <QTest>

using daylayer::core::formatToggleRequest;
using daylayer::core::kMaxRequestLine;
using daylayer::core::parseRequest;
using daylayer::core::ToggleRequest;

class TestRequest : public QObject {
    Q_OBJECT

private slots:
    void acceptsToggleWithAndWithoutToken() {
        QVERIFY(parseRequest("toggle\n").has_value());
        QVERIFY(parseRequest("toggle\n")
                    .value_or(ToggleRequest{.activationToken = "x"})
                    .activationToken.isEmpty());
        QCOMPARE(parseRequest("toggle abc_123/x:y\n").value_or(ToggleRequest{}).activationToken,
                 QString("abc_123/x:y"));
    }

    void rejectsMalformed_data() {
        QTest::addColumn<QByteArray>("line");
        QTest::newRow("no newline") << QByteArray("toggle");
        QTest::newRow("unknown") << QByteArray("quit\n");
        QTest::newRow("prefix") << QByteArray("toggles\n");
        QTest::newRow("empty token") << QByteArray("toggle \n");
        QTest::newRow("two tokens") << QByteArray("toggle a b\n");
        QTest::newRow("control char") << QByteArray("toggle a\tb\n");
        QTest::newRow("non-ascii") << QByteArray("toggle \xc3\xa9\n");
        QTest::newRow("long token") << QByteArray("toggle " + QByteArray(257, 'a') + "\n");
        QTest::newRow("oversized") << QByteArray(QByteArray(kMaxRequestLine, 'a') + "\n");
        QTest::newRow("empty") << QByteArray("\n");
    }
    void rejectsMalformed() {
        QFETCH(const QByteArray, line);
        QVERIFY(!parseRequest(line).has_value());
    }

    void formatRoundTripsAndDropsInvalidToken() {
        QCOMPARE(formatToggleRequest({}), QByteArray("toggle\n"));
        QCOMPARE(
            parseRequest(formatToggleRequest("tok-1")).value_or(ToggleRequest{}).activationToken,
            QString("tok-1"));
        QCOMPARE(formatToggleRequest("bad token"), QByteArray("toggle\n"));
        QCOMPARE(formatToggleRequest(QString::fromUtf8("é")), QByteArray("toggle\n"));
    }
};

QTEST_GUILESS_MAIN(TestRequest)
#include "test_request.moc"
