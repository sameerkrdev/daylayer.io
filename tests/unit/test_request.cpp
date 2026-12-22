// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ipc/request.h"

#include <QTest>

using daylayer::core::Action;
using daylayer::core::formatRequest;
using daylayer::core::isValidCommand;
using daylayer::core::kMaxRequestLine;
using daylayer::core::parseArguments;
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

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only comparisons.
    void acceptsCommands() {
        const Request sent{
            .action = Action::Run, .activationToken = "tok-1", .command = "app:org.x.desktop"};
        const Request received = parseRequest(formatRequest(sent)).value_or(Request{});
        QCOMPARE(received.action, Action::Run);
        QCOMPARE(received.command, sent.command);
        QCOMPARE(received.activationToken, sent.activationToken);
        QCOMPARE(parseRequest("run page.emoji\n").value_or(Request{}).command,
                 QString("page.emoji"));
        QVERIFY(isValidCommand("page.emoji"));
        QVERIFY(!isValidCommand(""));
        QVERIFY(!isValidCommand("two words"));
        QVERIFY(!isValidCommand("line\nbreak"));
        QVERIFY(!isValidCommand(QString::fromUtf8("日本")));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void carriesArguments() {
        const QMap<QString, QString> arguments =
            parseArguments({"time=50", QString::fromUtf8("goal=a=b & c?\nd é")})
                .value_or(QMap<QString, QString>());
        QCOMPARE(arguments.size(), 2);
        const Request sent{.action = Action::Run,
                           .activationToken = "tok-1",
                           .command = "focus.start",
                           .arguments = arguments};
        const QByteArray line = formatRequest(sent);
        QCOMPARE(line.count('\n'), 1);
        const Request received = parseRequest(line).value_or(Request{});
        QCOMPARE(received.command, sent.command);
        QCOMPARE(received.arguments, arguments);
        QCOMPARE(received.activationToken, sent.activationToken);
        QVERIFY(parseArguments({}).has_value());
        for (const QStringList& wrong :
             {QStringList{"time"}, QStringList{"=5"}, QStringList{"a=1", "a=2"},
              QStringList{QString("a=") + QChar(27)}, QStringList{"a=" + QString(1001, 'x')}}) {
            QVERIFY(!parseArguments(wrong).has_value());
        }
        for (const char* bad : {"run a ?\n", "run a ?x\n", "run a ?x=1&x=2\n", "run a ?x=%1B\n",
                                "toggle ?x=1 b\n", "run a ?x=1 b c\n"}) {
            QVERIFY(!parseRequest(bad).has_value());
        }
    }

    void rejectsMalformed_data() {
        QTest::addColumn<QByteArray>("line");
        QTest::newRow("run nothing") << QByteArray("run\n");
        QTest::newRow("run two") << QByteArray("run a b c\n");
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
        QCOMPARE(formatRequest({.action = Action::Open, .activationToken = {}, .command = {}}),
                 QByteArray("open\n"));
        const Request sent{.action = Action::Open, .activationToken = "tok-1", .command = {}};
        const Request received = parseRequest(formatRequest(sent)).value_or(Request{});
        QCOMPARE(received.action, sent.action);
        QCOMPARE(received.activationToken, sent.activationToken);
        QCOMPARE(formatRequest(
                     {.action = Action::Toggle, .activationToken = "bad token", .command = {}}),
                 QByteArray("toggle\n"));
        QCOMPARE(formatRequest({.action = Action::Toggle,
                                .activationToken = QString::fromUtf8("é"),
                                .command = {}}),
                 QByteArray("toggle\n"));
    }
};

QTEST_GUILESS_MAIN(TestRequest)
#include "test_request.moc"
