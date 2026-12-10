// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ipc/request.h"

#include <QTest>

using daylayer::core::Action;
using daylayer::core::formatRequest;
using daylayer::core::kMaxRequestLine;
using daylayer::core::parseRequest;
using daylayer::core::Request;

class TestRequest : public QObject {
    Q_OBJECT

private slots:
    void acceptsActions_data() {
        QTest::addColumn<QByteArray>("line");
        QTest::addColumn<Action>("action");
        QTest::addColumn<QString>("token");
        QTest::newRow("toggle") << QByteArray("toggle\n") << Action::Toggle << QString();
        QTest::newRow("open") << QByteArray("open\n") << Action::Open << QString();
        QTest::newRow("toggle with token")
            << QByteArray("toggle abc_123/x:y\n") << Action::Toggle << QString("abc_123/x:y");
        QTest::newRow("open with token")
            << QByteArray("open abc_123/x:y\n") << Action::Open << QString("abc_123/x:y");
    }
    void acceptsActions() {
        QFETCH(const QByteArray, line);
        QFETCH(const Action, action);
        QFETCH(const QString, token);
        const auto request = parseRequest(line);
        QVERIFY(request.has_value());
        QCOMPARE(request.value_or(Request{}).action, action);
        QCOMPARE(request.value_or(Request{}).activationToken, token);
    }

    void rejectsMalformed_data() {
        QTest::addColumn<QByteArray>("line");
        QTest::newRow("no newline") << QByteArray("toggle");
        QTest::newRow("unknown") << QByteArray("quit\n");
        QTest::newRow("prefix") << QByteArray("toggles\n");
        QTest::newRow("prefix of open") << QByteArray("opened\n");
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
        QCOMPARE(formatRequest({}), QByteArray("toggle\n"));
        QCOMPARE(formatRequest({.action = Action::Open, .activationToken = {}}),
                 QByteArray("open\n"));
        const Request sent{.action = Action::Open, .activationToken = "tok-1"};
        const Request received = parseRequest(formatRequest(sent)).value_or(Request{});
        QCOMPARE(received.action, sent.action);
        QCOMPARE(received.activationToken, sent.activationToken);
        QCOMPARE(formatRequest({.action = Action::Toggle, .activationToken = "bad token"}),
                 QByteArray("toggle\n"));
        QCOMPARE(
            formatRequest({.action = Action::Toggle, .activationToken = QString::fromUtf8("é")}),
            QByteArray("toggle\n"));
    }
};

QTEST_GUILESS_MAIN(TestRequest)
#include "test_request.moc"
