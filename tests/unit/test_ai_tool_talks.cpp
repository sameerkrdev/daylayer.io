// SPDX-License-Identifier: GPL-3.0-or-later
// Answers that use tools, and MCP servers, against stand-ins on this computer (AI-111, AI-112,
// AI-128, AI-129).
#include "ai/answer.h"
#include "ai/tools/mcp_connection.h"
#include "core/ai/tools/tool.h"
#include "stub_programs.h"

#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <functional>
#include <utility>

using daylayer::app::AiAnswer;
using daylayer::app::AiNetwork;
using daylayer::app::McpConnection;
using daylayer::core::AiApi;
using daylayer::core::AiProvider;
using daylayer::core::AiToolCall;
using daylayer::core::McpServer;
using namespace Qt::StringLiterals;

namespace {

// Gives each request the reply that `answer` has for it, and keeps the requests.
class StandIn : public QTcpServer {
public:
    explicit StandIn(std::function<QByteArray(const QByteArray&)> answer)
        : m_answer(std::move(answer)) {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket* socket = nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                const QByteArray request =
                    socket->property("request").toByteArray() + socket->readAll();
                socket->setProperty("request", request);
                const qsizetype head = request.indexOf("\r\n\r\n");
                const qsizetype length = request.toLower().indexOf("content-length: ");
                if (head < 0 || length < 0 ||
                    request.size() <
                        head + 4 +
                            request.mid(length + 16, request.indexOf('\r', length) - length - 16)
                                .toLongLong()) {
                    return;
                }
                asked.append(request);
                socket->write(m_answer(request));
                socket->disconnectFromHost();
            });
        });
    }
    [[nodiscard]] QString address(const QString& path = {}) const {
        return u"http://127.0.0.1:%1%2"_s.arg(serverPort()).arg(path);
    }

    // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes): a test's helper.
    QList<QByteArray> asked;

private:
    std::function<QByteArray(const QByteArray&)> m_answer;
};

QByteArray http(const QByteArray& body, const QByteArray& headers = {},
                const QByteArray& status = "200 OK") {
    return "HTTP/1.1 " + status + "\r\n" + headers + "Connection: close\r\n\r\n" + body;
}

AiProvider providerAt(const QString& address, AiApi api) {
    return {.id = u"test"_s,
            .name = u"Test"_s,
            .api = api,
            .address = address,
            .keyVariable = {},
            .models = {}};
}

QJsonArray oneTool() {
    return daylayer::core::toolList({{.name = u"look"_s,
                                      .group = u"look"_s,
                                      .title = u"Look"_s,
                                      .description = u"Looks"_s,
                                      .parameters = {}}});
}

constexpr auto kOllamaCall =
    R"({"message":{"tool_calls":[{"function":{"name":"look","arguments":{"x":1}}}]},"done":true})"
    "\n";
constexpr auto kOllamaText = R"({"message":{"content":"Seen"},"done":true})"
                             "\n";
constexpr auto kOpenAiCall =
    R"(data: {"choices":[{"delta":{"tool_calls":[{"index":0,"id":"a","function":{"name":"look",)"
    R"("arguments":"{\"x\":"}}]}}]})"
    "\n\n"
    R"(data: {"choices":[{"delta":{"tool_calls":[{"index":0,"function":{"arguments":"1}"}}]},)"
    R"("finish_reason":"tool_calls"}]})"
    "\n\ndata: [DONE]\n\n";
constexpr auto kOpenAiText = R"(data: {"choices":[{"delta":{"content":"Seen"}}]})"
                             "\n\ndata: [DONE]\n\n";

constexpr auto kHello = R"({"jsonrpc":"2.0","id":1,"result":{"protocolVersion":"2025-06-18"}})";
constexpr auto kOneTool = R"({"jsonrpc":"2.0","id":2,"result":{"tools":[{"name":"look"}]}})";
constexpr auto kNewTokens =
    R"({"access_token":"second","token_type":"Bearer","refresh_token":"next","expires_in":3600})";

McpServer signedInAt(const QString& address) {
    return {.id = u"test"_s,
            .name = u"Stub"_s,
            .program = {},
            .arguments = {},
            .variables = {},
            .address = address,
            .header = {},
            .signedIn = true};
}

daylayer::core::oauth::Grant grantAt(const QString& issuer) {
    return {.address = u"unused"_s,
            .token = issuer,
            .client = {.id = u"me"_s},
            .access = u"first"_s,
            .refresh = u"again"_s};
}

// One round with a tool that says "It is blue".
// NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
void oneRound(AiApi api, const QByteArray& call, const QByteArray& text) {
    const StandIn server([&](const QByteArray& request) {
        return http(request.contains("It is blue") ? text : call);
    });
    AiNetwork network;
    AiAnswer answer(network, providerAt(server.address(), api), u"m"_s,
                    {{.role = u"user"_s, .text = u"Hi"_s}}, nullptr);
    answer.waitForTools();
    QTest::qWait(50);
    QVERIFY(server.asked.isEmpty());
    QObject::connect(&answer, &AiAnswer::toolsWanted, &answer,
                     [&answer](const QList<AiToolCall>& calls) {
                         QCOMPARE(calls.size(), 1);
                         QCOMPARE(calls.constFirst().arguments.value(u"x"_s).toInt(), 1);
                         answer.goOn({{.role = u"tool"_s,
                                       .text = u"It is blue"_s,
                                       .calls = {},
                                       .callId = calls.constFirst().id,
                                       .tool = u"look"_s}},
                                     true);
                     });
    QSignalSpy finished(&answer, &AiAnswer::finished);
    answer.useTools(oneTool());
    QVERIFY(finished.wait(5000));
    QCOMPARE(finished.at(0).at(0).toString(), QString());
    QCOMPARE(answer.text(), u"Seen"_s);
    QCOMPARE(server.asked.size(), 2);
    QVERIFY(server.asked.at(0).contains("\"tools\""));
    QVERIFY(server.asked.at(1).contains("\"tool_calls\""));
}

} // namespace

class TestAiToolTalks : public QObject {
    Q_OBJECT

private slots:
    static void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    static void ollamaUsesATool() { oneRound(AiApi::Ollama, kOllamaCall, kOllamaText); }
    static void openAiUsesATool() { oneRound(AiApi::OpenAi, kOpenAiCall, kOpenAiText); }

    static void aModelWithoutToolsSaysSo() {
        const StandIn server([](const QByteArray&) {
            return http(R"({"error":"m does not support tools"})", {}, "400 Bad Request");
        });
        AiNetwork network;
        AiAnswer answer(network, providerAt(server.address(), AiApi::Ollama), u"m"_s,
                        {{.role = u"user"_s, .text = u"Hi"_s}}, nullptr);
        QSignalSpy finished(&answer, &AiAnswer::finished);
        answer.useTools(oneTool());
        QVERIFY(finished.wait(5000));
        QVERIFY(finished.at(0).at(0).toString().startsWith(u"This model cannot use tools"));
        QCOMPARE(server.asked.size(), 1);
    }

    static void theLastRoundEnds() {
        const StandIn server([](const QByteArray&) { return http(kOllamaCall); });
        AiNetwork network;
        AiAnswer answer(network, providerAt(server.address(), AiApi::Ollama), u"m"_s,
                        {{.role = u"user"_s, .text = u"Hi"_s}}, nullptr);
        connect(&answer, &AiAnswer::toolsWanted, &answer,
                [&answer] { answer.goOn({{.role = u"tool"_s, .text = u"x"_s}}, false); });
        QSignalSpy finished(&answer, &AiAnswer::finished);
        answer.useTools(oneTool());
        QVERIFY(finished.wait(5000));
        QVERIFY(finished.at(0).at(0).toString().startsWith(u"Stopped"));
        QCOMPARE(server.asked.size(), 2);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void aProgram() {
        const StubPrograms programs;
        programs.add(u"mcp-stub"_s, R"(
echo "token=$TOKEN other=$DAYLAYER_TEST_OTHER arg=$1" >&2
read -r line
echo '{"jsonrpc":"2.0","id":1,"result":{"protocolVersion":"2025-06-18"}}'
read -r line
read -r line
echo '{"jsonrpc":"2.0","id":2,"result":{"tools":[{"name":"look"}]}}'
read -r line
echo '{"jsonrpc":"2.0","id":3,"result":{"content":[{"type":"text","text":"Blue"}]}}'
cat > /dev/null
)");
        qputenv("DAYLAYER_TEST_OTHER", "leaked");
        McpConnection connection(McpServer{.id = u"test"_s,
                                           .name = u"Stub"_s,
                                           .program = u"mcp-stub"_s,
                                           .arguments = {u"$(touch x); a b"_s},
                                           .variables = {u"TOKEN"_s},
                                           .address = {},
                                           .header = {}});
        connection.startWith({{u"TOKEN"_s, u"abc"_s}});
        QTRY_COMPARE(connection.state(), McpConnection::State::Running);
        QCOMPARE(connection.tools().size(), 1);
        // Only the environment that was chosen, and no shell looked at the argument.
        QTRY_VERIFY(!connection.log().isEmpty());
        QCOMPARE(connection.log().constFirst(), u"token=abc other= arg=$(touch x); a b"_s);
        QString text;
        connection.call(u"look"_s, {}, [&text](const QString& answer, bool) { text = answer; });
        QTRY_COMPARE(text, u"Blue"_s);
        // Whoever still waits hears of the end.
        text.clear();
        connection.call(u"look"_s, {}, [&text](const QString& answer, bool) { text = answer; });
        connection.stop();
        QCOMPARE(connection.state(), McpConnection::State::Stopped);
        QTRY_VERIFY(!text.isEmpty());
        QVERIFY(connection.tools().isEmpty());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void aProgramThatEndsFails() {
        const StubPrograms programs;
        programs.add(u"mcp-stub"_s, "echo oops >&2\nexit 3\n");
        McpServer server{.id = u"test"_s,
                         .name = u"Stub"_s,
                         .program = u"mcp-stub"_s,
                         .arguments = {},
                         .variables = {},
                         .address = {},
                         .header = {}};
        McpConnection connection(server);
        connection.start();
        QTRY_COMPARE(connection.state(), McpConnection::State::Failed);
        QVERIFY(!connection.problem().isEmpty());
        server.program = u"mcp-missing"_s;
        McpConnection missing(server);
        missing.start();
        QCOMPARE(missing.state(), McpConnection::State::Failed);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void anAddress() {
        const StandIn server([](const QByteArray& request) {
            if (request.contains("\"initialize\"")) {
                return http(R"({"jsonrpc":"2.0","id":1,"result":{"protocolVersion":"2025-06-18"}})",
                            "Content-Type: application/json\r\nMcp-Session-Id: abc\r\n");
            }
            if (request.contains("tools/list")) {
                return http("event: message\n"
                            R"(data: {"jsonrpc":"2.0","id":2,"result":{"tools":[{"name":"look"}]}})"
                            "\n\n",
                            "Content-Type: text/event-stream\r\n");
            }
            return http({}, {}, "202 Accepted");
        });
        McpConnection connection(McpServer{.id = u"test"_s,
                                           .name = u"Stub"_s,
                                           .program = {},
                                           .arguments = {},
                                           .variables = {},
                                           .address = server.address(u"/mcp"_s),
                                           .header = u"Authorization"_s});
        connection.startWith({{u"Authorization"_s, u"Bearer key"_s}});
        QTRY_COMPARE(connection.state(), McpConnection::State::Running);
        QCOMPARE(connection.tools().size(), 1);
        QVERIFY(server.asked.constFirst().toLower().contains("authorization: bearer key\r\n"));
        QVERIFY(server.asked.constLast().toLower().contains("mcp-session-id: abc\r\n"));
        QVERIFY(server.asked.constLast().toLower().contains("mcp-protocol-version: 2025-06-18"));
    }

    // The first token has ended for the server; the second one comes with a refresh.
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void tokensAreRenewedOnce() {
        const StandIn issuer([](const QByteArray&) { return http(kNewTokens); });
        const StandIn server([](const QByteArray& request) {
            if (!request.toLower().contains("authorization: bearer second")) {
                return http({}, {}, "401 Unauthorized");
            }
            if (request.contains("\"initialize\"")) {
                return http(kHello);
            }
            return request.contains("tools/list") ? http(kOneTool) : http({}, {}, "202 Accepted");
        });
        McpConnection connection(signedInAt(server.address(u"/mcp"_s)));
        const QSignalSpy renewed(&connection, &McpConnection::renewed);
        connection.startWith({}, grantAt(issuer.address(u"/token"_s)));
        QTRY_COMPARE(connection.state(), McpConnection::State::Running);
        QCOMPARE(issuer.asked.size(), 1);
        QVERIFY(issuer.asked.constFirst().contains("refresh_token=again"));
        QVERIFY(!issuer.asked.constFirst().toLower().contains("bearer")); // Only for the server.
        QCOMPARE(renewed.size(), 1);
        QCOMPARE(renewed.at(0).at(0).value<daylayer::core::oauth::Grant>().refresh, u"next"_s);
        QVERIFY(!connection.log().join(u' ').contains(u"second"));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void aSignInThatEnded() {
        const StandIn issuer([](const QByteArray&) {
            return http(R"({"error":"invalid_grant","error_description":"again"})", {},
                        "400 Bad Request");
        });
        const StandIn server([](const QByteArray&) { return http({}, {}, "401 Unauthorized"); });
        McpConnection connection(signedInAt(server.address(u"/mcp"_s)));
        connection.startWith({}, grantAt(issuer.address(u"/token"_s)));
        QTRY_COMPARE(connection.state(), McpConnection::State::Failed);
        QVERIFY(connection.problem().contains(u"Sign in again"));
        QCOMPARE(issuer.asked.size(), 1);
        QCOMPARE(server.asked.size(), 1);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void theHeaderGoesNowhereElse() {
        const StandIn other([](const QByteArray&) { return http({}); });
        const StandIn server([&other](const QByteArray&) {
            return http({}, "Location: " + other.address().toUtf8() + "/\r\n",
                        "307 Temporary Redirect");
        });
        McpServer entry{.id = u"test"_s,
                        .name = u"Stub"_s,
                        .program = {},
                        .arguments = {},
                        .variables = {},
                        .address = server.address(),
                        .header = u"Authorization"_s};
        McpConnection connection(entry);
        connection.startWith({{u"Authorization"_s, u"Bearer key"_s}});
        QTRY_COMPARE(connection.state(), McpConnection::State::Failed);
        QTest::qWait(50);
        QVERIFY(other.asked.isEmpty());
        entry.address = u"http://192.0.2.1/mcp"_s; // Not encrypted.
        McpConnection plain(entry);
        plain.startWith({{u"Authorization"_s, u"Bearer key"_s}});
        QTRY_COMPARE(plain.state(), McpConnection::State::Failed);
        QVERIFY(plain.problem().contains(u"https://"));
    }
};

QTEST_GUILESS_MAIN(TestAiToolTalks)
#include "test_ai_tool_talks.moc"
