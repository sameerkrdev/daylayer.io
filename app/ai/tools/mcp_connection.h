// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ai/answer.h"
#include "core/ai/tools/mcp.h"
#include "core/ai/tools/oauth.h"

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <cstdint>
#include <memory>

class QNetworkReply;
class QNetworkRequest;
class QProcess;

namespace daylayer::app {

// One MCP server (AI-128, AI-129, AI-131): a program that Daylayer starts and talks to over its
// standard input and output, or an address. It gets only the environment named here, and the
// header only at its own address.
class McpConnection : public QObject {
    Q_OBJECT

public:
    enum class State : std::uint8_t { Stopped, Starting, Running, Failed };

    explicit McpConnection(core::McpServer server, QObject* parent = nullptr);
    ~McpConnection() override;
    Q_DISABLE_COPY_MOVE(McpConnection)

    // Reads the values from the keyring first. Nothing happens while it starts or runs.
    void start();
    // The same with the values at hand: of the variables, or of the header under its name.
    // `grant` is what a sign-in in the browser gave for this server (AI-190).
    void startWith(const QHash<QString, QString>& secrets, const core::oauth::Grant& grant = {});
    void stop();
    void call(const QString& tool, const QJsonObject& arguments, const core::McpClient::Done& done);

    [[nodiscard]] State state() const { return m_state; }
    [[nodiscard]] const QString& problem() const { return m_problem; }
    [[nodiscard]] const core::McpServer& server() const { return m_server; }
    [[nodiscard]] QList<core::AiTool> tools() const;
    // What it wrote and what went wrong, the last lines. In memory only.
    [[nodiscard]] const QStringList& log() const { return m_log; }

    // Where the values are kept.
    [[nodiscard]] static QString keyName(const QString& id) { return QStringLiteral("mcp:") + id; }
    [[nodiscard]] static QString grantName(const QString& id) {
        return QStringLiteral("mcp-sign-in:") + id;
    }
    [[nodiscard]] static QHash<QString, QString> secretsIn(const QString& stored);
    [[nodiscard]] static QString toStore(const QHash<QString, QString>& secrets);
    // For the issuer that a sign-in goes to. Redirects are not followed.
    [[nodiscard]] static QNetworkRequest tokenRequest(const QString& address,
                                                      const core::oauth::TokenRequest& what);

signals:
    // Its state or its tools changed.
    void changed();
    // New tokens to keep: the old ones may not work any more.
    void renewed(const daylayer::core::oauth::Grant& grant);

private:
    void startProgram();
    void readProgram();
    void send(const QByteArray& message);
    // `again` is for a message that waited for new tokens: it does not wait twice.
    void post(const QByteArray& message, bool again = false);
    void answered(QNetworkReply* reply, const QByteArray& message, bool again);
    void finished(QNetworkReply& reply, core::McpEvents& events, bool request);
    // Whether the refusal of `message` is one that new tokens may mend; it is sent again then.
    bool sendsAgain(const QNetworkReply& reply, const QByteArray& message);
    void refused(int status);
    // Asks for new tokens, once, and then sends all that waits for them.
    void renew(const QByteArray& message);
    void takeRenewed(QNetworkReply& reply);
    void setState(State state);
    void fail(const QString& problem);
    void close();
    void note(const QString& line);

    core::McpServer m_server;
    QHash<QString, QString> m_secrets;
    core::oauth::Grant m_grant;  // Empty without a sign-in.
    QList<QByteArray> m_waiting; // Messages for when the tokens are renewed.
    bool m_renewing = false;
    std::unique_ptr<core::McpClient> m_client;
    QProcess* m_process = nullptr;
    AiNetwork m_network;
    QObject* m_requests = nullptr; // Owns the replies on their way.
    QByteArray m_session;          // The HTTP server's name for this talk.
    QByteArray m_rest;
    QTimer m_patience;
    QStringList m_log;
    QString m_problem;
    State m_state = State::Stopped;
};

} // namespace daylayer::app
