// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/tools/mcp_sign_in.h"

#include "ai/tools/mcp_connection.h"
#include "core/ai/provider.h"
#include "core/ai/tools/tool.h"
#include "launcher/launch.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QTcpSocket>
#include <QTimer>

#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
namespace oauth = core::oauth;

namespace {

constexpr std::chrono::seconds kPatience{20};
constexpr std::chrono::minutes kSignIn{5}; // For the user in the browser.
constexpr std::chrono::seconds kBrowser{10};
constexpr qint64 kMaxReply = 1'000'000;
constexpr qint64 kMaxRequest = 16'000;

// As a browser sees it, so that letters that only look like others do not hide.
QString hostOf(const QString& address) {
    return QUrl(address).host(QUrl::FullyEncoded);
}

QByteArray page(const QByteArray& status, const QString& text) {
    const QByteArray body =
        u"<!doctype html><meta charset=\"utf-8\"><title>Daylayer</title>"
        "<body style=\"font:16px sans-serif;margin:3em\">%1</body>"_s.arg(text.toHtmlEscaped())
            .toUtf8();
    return "HTTP/1.1 " + status +
           "\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\n"
           "Referrer-Policy: no-referrer\r\nConnection: close\r\nContent-Length: " +
           QByteArray::number(body.size()) + "\r\n\r\n" + body;
}

} // namespace

McpSignIn::McpSignIn(core::McpServer server, QObject* parent)
    : QObject(parent), m_server(std::move(server)) {
    m_door.setProxy(QNetworkProxy::NoProxy);
    connect(&m_door, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket* socket = m_door.nextPendingConnection()) {
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] { hear(*socket); });
            QTimer::singleShot(kBrowser, socket, [socket] { socket->abort(); });
        }
    });
    QTimer::singleShot(0, this, &McpSignIn::look); // After the caller has connected.
}

QVariantMap McpSignIn::row() const {
    QStringList others;
    for (const QString& address : {m_issuer.token, m_issuer.registry}) {
        const QString host = hostOf(address);
        if (!host.isEmpty() && host != hostOf(m_issuer.signIn) && !others.contains(host)) {
            others.append(host);
        }
    }
    return {{u"id"_s, m_server.id},
            {u"step"_s, m_step},
            {u"host"_s, hostOf(m_issuer.signIn)},
            {u"others"_s, others.join(u", "_s)},
            {u"scope"_s, core::visibleText(m_attempt.scope.left(1000))}};
}

void McpSignIn::fail(const QString& problem) {
    if (!std::exchange(m_over, true)) {
        m_door.close();
        emit failed(problem);
    }
}

void McpSignIn::fetch(QNetworkRequest request, const QByteArray& body, const Got& got) {
    // Not to another place than the one that was checked or shown.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(kPatience);
    QNetworkReply* reply = body.isEmpty() ? m_network.get(request) : m_network.post(request, body);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64) {
        if (received > kMaxReply) {
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, got] {
        reply->deleteLater();
        if (!m_over) {
            got(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
                reply->readAll(), reply->rawHeader("WWW-Authenticate"));
        }
    });
}

// The question that every talk starts with, without a token: the refusal says where to sign in.
void McpSignIn::look() {
    if (!core::isAllowedAddress(m_server.address)) {
        fail(tr("The address must start with https://, or be on this computer."));
        return;
    }
    const QJsonObject params{
        {u"protocolVersion"_s, u"2025-06-18"_s},
        {u"capabilities"_s, QJsonObject()},
        {u"clientInfo"_s, QJsonObject{{u"name"_s, u"daylayer"_s},
                                      {u"version"_s, QCoreApplication::applicationVersion()}}}};
    const QJsonObject message{{u"jsonrpc"_s, u"2.0"_s},
                              {u"id"_s, 1},
                              {u"method"_s, u"initialize"_s},
                              {u"params"_s, params}};
    QNetworkRequest request{QUrl(m_server.address)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_s);
    request.setRawHeader("Accept", "application/json, text/event-stream");
    fetch(request, QJsonDocument(message).toJson(QJsonDocument::Compact),
          [this](int status, const QByteArray&, const QByteArray& header) {
              if (status == 0) {
                  fail(tr("The server could not be reached."));
              } else if (status >= 200 && status < 300) {
                  fail(tr("This server wants no sign-in. Start it."));
              } else {
                  const oauth::Challenge challenge = oauth::challengeIn(header);
                  findResource(oauth::resourceAddresses(m_server.address, challenge.metadata),
                               challenge.scope);
              }
          });
}

// NOLINTNEXTLINE(misc-no-recursion): the list gets shorter each time.
void McpSignIn::findResource(QList<QUrl> places, const QString& scope) {
    if (places.isEmpty()) {
        fail(tr("This server does not say how to sign in, or not as MCP asks for since June "
                "2025. Some take a token in a header."));
        return;
    }
    const QNetworkRequest request(places.takeFirst());
    // NOLINTNEXTLINE(misc-no-recursion): the list gets shorter each time.
    fetch(request, {}, [this, places, scope](int status, const QByteArray& body, const auto&) {
        const auto found = status == 200 ? oauth::resourceIn(body, m_server.address) : std::nullopt;
        if (!found) {
            findResource(places, scope);
            return;
        }
        m_attempt.resource = found->name;
        m_attempt.scope = scope.isEmpty() ? found->scopes.join(u' ') : scope;
        findIssuer(found->issuer, oauth::issuerAddresses(found->issuer));
    });
}

// NOLINTNEXTLINE(misc-no-recursion): the list gets shorter each time.
void McpSignIn::findIssuer(const QString& issuer, QList<QUrl> places) {
    if (places.isEmpty()) {
        fail(tr("%1, which signs people in for this server, does not do it in a way that "
                "Daylayer trusts.")
                 .arg(hostOf(issuer)));
        return;
    }
    const QNetworkRequest request(places.takeFirst());
    // NOLINTNEXTLINE(misc-no-recursion): the list gets shorter each time.
    fetch(request, {}, [this, places, issuer](int status, const QByteArray& body, const auto&) {
        const auto found = status == 200 ? oauth::issuerIn(body, issuer) : std::nullopt;
        if (!found) {
            findIssuer(issuer, places);
            return;
        }
        m_issuer = *found;
        if (m_server.clientId.isEmpty() && m_issuer.registry.isEmpty()) {
            fail(tr("%1 does not take new programs by itself. Register one there, for the "
                    "address http://127.0.0.1/callback, and put its client ID into this server's "
                    "form.")
                     .arg(hostOf(m_issuer.signIn)));
            return;
        }
        m_step = u"asking"_s;
        emit changed();
    });
}

void McpSignIn::agree() {
    if (m_over || m_step != u"asking") {
        return;
    }
    if (!m_door.listen(QHostAddress::LocalHost)) {
        fail(tr("No address on this computer is free for the answer."));
        return;
    }
    m_attempt.redirect = u"http://127.0.0.1:%1/callback"_s.arg(m_door.serverPort());
    m_step = u"waiting"_s;
    emit changed();
    QTimer::singleShot(kSignIn, this, [this] { fail(tr("Nobody signed in in time.")); });
    if (!m_server.clientId.isEmpty()) {
        m_client = {.id = m_server.clientId};
        openBrowser();
        return;
    }
    QNetworkRequest request{QUrl(m_issuer.registry)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_s);
    request.setRawHeader("Accept", "application/json");
    fetch(request, oauth::registration(m_attempt.redirect),
          [this](int status, const QByteArray& body, const QByteArray&) {
              const auto client =
                  status == 200 || status == 201 ? oauth::clientIn(body) : std::nullopt;
              if (!client) {
                  fail(tr("%1 did not take Daylayer as a new program.")
                           .arg(hostOf(m_issuer.registry)));
                  return;
              }
              m_client = *client;
              openBrowser();
          });
}

void McpSignIn::openBrowser() {
    m_attempt.client = m_client.id;
    m_attempt.state = oauth::randomText();
    m_attempt.verifier = oauth::randomText();
    if (const QString problem = launch::open(oauth::signInUrl(m_issuer, m_attempt));
        !problem.isEmpty()) {
        fail(problem);
    }
}

void McpSignIn::hear(QTcpSocket& socket) {
    const QByteArray request = socket.peek(kMaxRequest);
    if (!request.contains("\r\n\r\n")) {
        if (request.size() >= kMaxRequest) {
            socket.abort();
        }
        return; // The rest is on its way.
    }
    socket.disconnect(this);
    (void)socket.readAll();
    const oauth::Redirect redirect =
        oauth::redirectIn(request.first(request.indexOf("\r\n")), m_attempt, m_issuer);
    if (!redirect.ours) {
        // Something else on this computer asked, or guessed. The sign-in goes on.
        socket.write(page("404 Not Found", tr("There is nothing here.")));
    } else {
        socket.write(page("200 OK", tr("Daylayer has the answer. You can close this tab.")));
    }
    socket.flush();
    socket.disconnectFromHost();
    if (redirect.ours && !m_over) {
        takeRedirect(redirect);
    }
}

void McpSignIn::takeRedirect(const oauth::Redirect& redirect) {
    m_door.close();
    if (!redirect.problem.isEmpty()) {
        fail(redirect.problem == u"access_denied"
                 ? tr("You refused it in the browser.")
                 : tr("The sign-in failed (%1).").arg(redirect.problem));
        return;
    }
    const oauth::TokenRequest wanted = oauth::codeRequest(m_attempt, m_client, redirect.code);
    m_attempt.state.clear(); // It counts once.
    fetch(McpConnection::tokenRequest(m_issuer.token, wanted), wanted.body,
          [this](int status, const QByteArray& body, const QByteArray&) {
              oauth::Grant grant{.address = m_server.address,
                                 .token = m_issuer.token,
                                 .resource = m_attempt.resource,
                                 .client = m_client};
              if (status != 200 || !oauth::takeTokens(grant, body, QDateTime::currentDateTime())) {
                  fail(tr("%1 gave no token.").arg(hostOf(m_issuer.token)));
                  return;
              }
              m_over = true;
              emit done(grant);
          });
}

} // namespace daylayer::app
