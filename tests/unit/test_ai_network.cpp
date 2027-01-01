// SPDX-License-Identifier: GPL-3.0-or-later
// The AI client against a stand-in server on this computer, and what an answer may show.
#include "ai/answer.h"
#include "ai/answer_html.h"
#include "ai/secrets.h"

#include <QNetworkRequest>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <memory>
#include <optional>

using daylayer::app::AiAnswer;
using daylayer::app::AiNetwork;
using daylayer::app::answerHtml;
using daylayer::core::AiApi;
using daylayer::core::AiProvider;
using namespace Qt::StringLiterals;

namespace {

// Gives the same reply to every request and keeps what was asked.
class StandIn : public QTcpServer {
public:
    explicit StandIn(QByteArray reply, bool close = true) {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this, reply = std::move(reply), close] {
            QTcpSocket* socket = nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [this, socket, reply, close] {
                asked += socket->readAll();
                const qsizetype head = asked.indexOf("\r\n\r\n");
                const qsizetype length = asked.toLower().indexOf("content-length: ");
                const qsizetype body =
                    length < 0 ? 0
                               : asked.mid(length + 16, asked.indexOf('\r', length) - length - 16)
                                     .toLongLong();
                if (head < 0 || asked.size() < head + 4 + body) {
                    return;
                }
                socket->write(reply);
                if (close) {
                    socket->disconnectFromHost();
                }
            });
        });
    }
    [[nodiscard]] QString address(const QString& path = {}) const {
        return u"http://127.0.0.1:%1%2"_s.arg(serverPort()).arg(path);
    }

    QByteArray asked;
};

QByteArray http(const QByteArray& status, const QByteArray& body) {
    return "HTTP/1.1 " + status + "\r\nConnection: close\r\n\r\n" + body;
}

AiProvider providerAt(const QString& address, AiApi api, const QString& variable = {}) {
    return {.id = u"test"_s,
            .name = u"Test"_s,
            .api = api,
            .address = address,
            .keyVariable = variable,
            .models = {}};
}

struct Result {
    QString text;
    QString problem;
};

Result ask(const AiProvider& provider, const QString& model = u"m"_s) {
    AiNetwork network;
    const AiAnswer answer(network, provider, model, {{.role = u"user"_s, .text = u"Hi"_s}},
                          nullptr);
    QSignalSpy finished(&answer, &AiAnswer::finished);
    if (!finished.wait(5000)) {
        return {.text = {}, .problem = u"timed out"_s};
    }
    return {.text = answer.text(), .problem = finished.at(0).at(0).toString()};
}

} // namespace

class TestAiNetwork : public QObject {
    Q_OBJECT

private slots:
    static void initTestCase() {
        qputenv("DAYLAYER_TEST_AI_KEY", "secret-key");
        // A proxy would see what stays on this computer.
        qputenv("http_proxy", "http://127.0.0.1:9");
    }

    static void ollamaAnswers() {
        const StandIn server(http("200 OK", "{\"message\":{\"content\":\"Hel\"}}\n"
                                            "{\"message\":{\"content\":\"lo\"},\"done\":true}\n"));
        const Result result = ask(providerAt(server.address(), AiApi::Ollama));
        QCOMPARE(result.problem, QString());
        QCOMPARE(result.text, u"Hello"_s);
        QVERIFY(server.asked.startsWith("POST /api/chat "));
        QVERIFY(!server.asked.contains("Authorization"));
    }

    static void theKeyGoesInTheHeader() {
        const StandIn server(http("200 OK",
                                  "data: {\"choices\":[{\"delta\":{\"content\":\"Yes\"}}]}\n\n"
                                  "data: [DONE]\n\n"));
        const Result result =
            ask(providerAt(server.address(u"/v1"_s), AiApi::OpenAi, u"DAYLAYER_TEST_AI_KEY"_s));
        QCOMPARE(result.problem, QString());
        QCOMPARE(result.text, u"Yes"_s);
        QVERIFY(server.asked.startsWith("POST /v1/chat/completions "));
        QVERIFY(server.asked.toLower().contains("authorization: bearer secret-key\r\n"));
    }

    static void aMissingKeyAsksNobody() {
        const StandIn server(http("200 OK", {}));
        const Result result =
            ask(providerAt(server.address(), AiApi::OpenAi, u"DAYLAYER_TEST_NOT_SET"_s));
        QVERIFY(result.problem.contains(u"DAYLAYER_TEST_NOT_SET"));
        QVERIFY(server.asked.isEmpty());
    }

    static void redirectsAreNotFollowed() {
        const StandIn other(http("200 OK", {}));
        const StandIn server("HTTP/1.1 307 Temporary Redirect\r\nLocation: " +
                             other.address().toUtf8() + "/\r\nConnection: close\r\n\r\n");
        const Result result =
            ask(providerAt(server.address(), AiApi::OpenAi, u"DAYLAYER_TEST_AI_KEY"_s));
        QVERIFY(result.problem.contains(u"307"));
        QTest::qWait(50);
        QVERIFY(other.asked.isEmpty());
    }

    static void plainHttpElsewhereIsRefused() {
        const Result result = ask(providerAt(u"http://192.0.2.1/v1"_s, AiApi::OpenAi));
        QVERIFY(result.problem.contains(u"https://"));
    }

    static void errorsAreExplained() {
        const StandIn server(http("401 Unauthorized", R"({"error":{"message":"Bad key"}})"));
        const Result result =
            ask(providerAt(server.address(), AiApi::OpenAi, u"DAYLAYER_TEST_AI_KEY"_s));
        QVERIFY(result.problem.contains(u"did not accept the key"));
        QVERIFY(result.problem.contains(u"Bad key"));
        QVERIFY(!result.problem.contains(u"secret-key"));
        // Port 1 has no server.
        QVERIFY(ask(providerAt(u"http://127.0.0.1:1"_s, AiApi::Ollama))
                    .problem.contains(u"not running"));
    }

    static void aBrokenAnswerSaysSo() {
        const StandIn server(http("200 OK", "{\"message\":{\"content\":\"Half\"}}\n"));
        const Result result = ask(providerAt(server.address(), AiApi::Ollama));
        QCOMPARE(result.text, u"Half"_s);
        QVERIFY(!result.problem.isEmpty());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void stopKeepsWhatCame() {
        const StandIn server("HTTP/1.1 200 OK\r\n\r\n{\"message\":{\"content\":\"So far\"}}\n"_ba,
                             false);
        AiNetwork network;
        AiAnswer answer(network, providerAt(server.address(), AiApi::Ollama), u"m"_s,
                        {{.role = u"user"_s, .text = u"Hi"_s}}, nullptr);
        const QSignalSpy finished(&answer, &AiAnswer::finished);
        const QSignalSpy grew(&answer, &AiAnswer::grew);
        QTRY_COMPARE(grew.size(), 1);
        answer.stop();
        QCOMPARE(finished.size(), 1);
        QCOMPARE(answer.text(), u"So far"_s);
        QTest::qWait(50);
        QCOMPARE(finished.size(), 1);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void choosesAModelThatStaysHere() {
        const StandIn server(
            http("200 OK", R"({"models":[{"name":"big:cloud"},{"name":"small:1b"}]})"));
        AiNetwork network;
        const AiAnswer answer(network, providerAt(server.address(), AiApi::Ollama), {},
                              {{.role = u"user"_s, .text = u"Hi"_s}}, nullptr);
        QTRY_COMPARE(answer.model(), u"small:1b"_s);
    }

    static void nothingInAnAnswerLoads() {
        const QString html = answerHtml(
            u"![a cat](https://example.com/cat.png) <img src=\"https://example.com/x\"> "
            "[site](https://example.com) [run](file:///bin/sh) [js](javascript:x) **bold**\n\n"
            "[![p](file:///etc/passwd)](https://example.com)\n\n| a | b |\n|---|---|\n"
            "| ![q](https://example.com/q) | c |"_s,
            Qt::blue);
        QVERIFY(!html.contains(u"<img"));
        QVERIFY(!html.contains(u"file:"));
        QVERIFY(!html.contains(u"javascript:"));
        QVERIFY(html.contains(u"[picture: a cat]"));
        QVERIFY(html.contains(u"&lt;img"));
        QVERIFY(html.contains(u"href=\"https://example.com\""));
        QVERIFY(html.contains(u"bold"));
        QVERIFY(html.contains(u"<table"));
    }

    static void marksThatMarkdownHasNot() {
        const QString html = answerHtml(u"a <u>b c</u> d ==e== a == b == c `==f==`\n\n"
                                        "```js\n==g==\n```"_s,
                                        Qt::blue);
        QVERIFY(!html.contains(u"u&gt;"));
        QVERIFY(html.contains(u"underline;\">b c<"));
        QVERIFY(html.contains(u";\">e<"));
        QVERIFY(html.contains(u"a == b == c"));
        QVERIFY(html.contains(u"==f=="));
        QVERIFY(html.contains(u"==g=="));
    }

    // Only with a keyring made for it: DAYLAYER_TEST_KEYRING=1 inside a dbus-run-session.
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void keyring() {
        if (qEnvironmentVariableIsEmpty("DAYLAYER_TEST_KEYRING")) {
            QSKIP("Not in a session with a test keyring.");
        }
        namespace secrets = daylayer::app::secrets;
        const QString server = u"https://keyring.example"_s;
        QObject context;
        std::optional<QString> problem;
        const auto done = [&problem](const QString& text) { problem = text; };
        secrets::store(server, u"one"_s, &context, done);
        QTRY_VERIFY(problem.has_value());
        QCOMPARE(problem.value_or(u"none"_s), QString());
        problem.reset();
        secrets::store(server, u"two"_s, &context, done);
        QTRY_VERIFY(problem.has_value());
        std::optional<QString> key;
        secrets::read(server, &context,
                      [&key](const QString& found, const QString&) { key = found; });
        QTRY_COMPARE(key.value_or(QString()), u"two"_s);
        key.reset();
        secrets::read(u"https://other.example"_s, &context,
                      [&key](const QString& found, const QString&) { key = found; });
        QTRY_VERIFY(key.has_value());
        QCOMPARE(key.value_or(u"none"_s), QString());
        problem.reset();
        secrets::remove(server, &context, done);
        QTRY_VERIFY(problem.has_value());
        std::optional<bool> has;
        secrets::has(server, &context, [&has](bool found) { has = found; });
        QTRY_VERIFY(has.has_value());
        QVERIFY(!has.value_or(true));
    }
};

QTEST_MAIN(TestAiNetwork)
#include "test_ai_network.moc"
