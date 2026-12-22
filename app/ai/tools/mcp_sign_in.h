// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ai/answer.h"
#include "core/ai/tools/mcp.h"
#include "core/ai/tools/oauth.h"

#include <QByteArray>
#include <QList>
#include <QNetworkRequest>
#include <QObject>
#include <QString>
#include <QTcpServer>
#include <QUrl>
#include <QVariantMap>

#include <functional>

class QTcpSocket;

namespace daylayer::app {

// One sign-in to an MCP server in the browser (AI-190, ADR 0030). It asks the server who signs
// people in, shows that, and opens the browser only after agree(). The answer comes back to an
// address on this computer that is open only meanwhile. Deleting it ends it.
class McpSignIn : public QObject {
    Q_OBJECT

public:
    explicit McpSignIn(core::McpServer server, QObject* parent = nullptr);

    // {id, step, host, others, scope}: `step` is "looking", "asking" or "waiting", `host` where
    // the browser goes and `others` where else something is sent.
    [[nodiscard]] QVariantMap row() const;
    [[nodiscard]] const core::McpServer& server() const { return m_server; }
    void agree();

signals:
    void changed();
    void failed(const QString& problem);
    void done(const daylayer::core::oauth::Grant& grant);

private:
    using Got = std::function<void(int status, const QByteArray& body, const QByteArray& header)>;

    void look();
    // Tries one address after the other.
    void findResource(QList<QUrl> places, const QString& scope);
    void findIssuer(const QString& issuer, QList<QUrl> places);
    void fetch(QNetworkRequest request, const QByteArray& body, const Got& got);
    void openBrowser();
    void hear(QTcpSocket& socket);
    void takeRedirect(const core::oauth::Redirect& redirect);
    void fail(const QString& problem);

    core::McpServer m_server;
    AiNetwork m_network;
    QTcpServer m_door;
    core::oauth::Issuer m_issuer;
    core::oauth::Client m_client;
    core::oauth::Attempt m_attempt;
    QString m_step = QStringLiteral("looking");
    bool m_over = false;
};

} // namespace daylayer::app
