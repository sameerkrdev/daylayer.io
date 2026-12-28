// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/tools/mcp_connection.h"

#include "ai/secrets.h"
#include "core/ai/private_file.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>

#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr std::chrono::seconds kStart{60}; // Some are downloaded first, as by npx.
constexpr std::chrono::minutes kCall{5};
constexpr std::chrono::seconds kGoodbye{2};
constexpr std::chrono::seconds kRenewal{30};
constexpr qint64 kMaxTokens = 100'000;
constexpr qsizetype kMaxMessage = 8'000'000;
constexpr qsizetype kMostLines = 200;
constexpr qsizetype kMaxLine = 500;

// What most programs need, and nothing that may hold a secret.
QProcessEnvironment plainEnvironment() {
    const QProcessEnvironment all = QProcessEnvironment::systemEnvironment();
    QProcessEnvironment result;
    for (const QString& name : {u"PATH"_s, u"HOME"_s, u"USER"_s, u"LOGNAME"_s, u"SHELL"_s,
                                u"LANG"_s, u"LC_ALL"_s, u"TZ"_s, u"TMPDIR"_s}) {
        if (all.contains(name)) {
            result.insert(name, all.value(name));
        }
    }
    return result;
}

bool isStream(const QNetworkReply& reply) {
    return reply.header(QNetworkRequest::ContentTypeHeader)
        .toString()
        .startsWith(u"text/event-stream");
}

} // namespace

McpConnection::McpConnection(core::McpServer server, QObject* parent)
    : QObject(parent), m_server(std::move(server)) {
    m_patience.setSingleShot(true);
    connect(&m_patience, &QTimer::timeout, this,
            [this] { fail(tr("It did not get ready in time.")); });
}

McpConnection::~McpConnection() {
    if (m_process != nullptr) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(1000);
    }
}

QHash<QString, QString> McpConnection::secretsIn(const QString& stored) {
    QHash<QString, QString> result;
    const QJsonObject values = QJsonDocument::fromJson(stored.toUtf8()).object();
    for (auto it = values.begin(); it != values.end(); ++it) {
        result.insert(it.key(), it.value().toString());
    }
    return result;
}

QString McpConnection::toStore(const QHash<QString, QString>& secrets) {
    QJsonObject values;
    for (auto it = secrets.cbegin(); it != secrets.cend(); ++it) {
        values.insert(it.key(), it.value());
    }
    return QString::fromUtf8(QJsonDocument(values).toJson(QJsonDocument::Compact));
}

void McpConnection::setState(State state) {
    m_state = state;
    emit changed();
}

void McpConnection::note(const QString& line) {
    m_log.append(core::visibleText(line.left(kMaxLine)));
    if (m_log.size() > kMostLines) {
        m_log.removeFirst();
    }
}

QList<core::AiTool> McpConnection::tools() const {
    return m_state == State::Running && m_client ? m_client->tools() : QList<core::AiTool>();
}

void McpConnection::start() {
    if (m_state == State::Starting || m_state == State::Running) {
        return;
    }
    if (m_server.variables.isEmpty() && m_server.header.isEmpty() && !m_server.signedIn) {
        startWith({});
        return;
    }
    m_problem.clear();
    setState(State::Starting);
    if (m_server.signedIn) {
        secrets::read(
            grantName(m_server.id), this, [this](const QString& stored, const QString& failed) {
                if (m_state != State::Starting) {
                    return; // Stopped meanwhile.
                }
                const auto grant = core::oauth::grantOf(stored, m_server.address);
                if (grant) {
                    startWith({}, *grant);
                } else {
                    fail(failed.isEmpty() ? tr("The sign-in is gone. Sign in again.") : failed);
                }
            });
        return;
    }
    secrets::read(keyName(m_server.id), this, [this](const QString& stored, const QString& failed) {
        if (m_state != State::Starting) {
            return; // Stopped meanwhile.
        }
        if (stored.isEmpty()) {
            fail(failed.isEmpty() ? tr("Its values are not in the keyring. Edit it to set them.")
                                  : failed);
            return;
        }
        startWith(secretsIn(stored));
    });
}

void McpConnection::startWith(const QHash<QString, QString>& secrets,
                              const core::oauth::Grant& grant) {
    close();
    m_secrets = secrets;
    m_grant = grant;
    m_problem.clear();
    m_requests = new QObject(this);
    m_client = std::make_unique<core::McpClient>(
        m_server, core::McpClient::Host{
                      .send = [this](const QByteArray& message) { send(message); },
                      .toolsChanged =
                          [this] {
                              m_patience.stop();
                              setState(State::Running);
                          },
                      // Not now: it is called from inside the client.
                      .failed =
                          [this](const QString& problem) {
                              QMetaObject::invokeMethod(
                                  this, [this, problem] { fail(problem); }, Qt::QueuedConnection);
                          },
                      .log = [this](const QString& line) { note(line); }});
    setState(State::Starting);
    m_patience.start(kStart);
    if (!m_server.isHttp()) {
        startProgram();
    }
    if (m_state == State::Starting) {
        m_client->start(QCoreApplication::applicationVersion());
    }
}

void McpConnection::startProgram() {
    const QString program = QStandardPaths::findExecutable(m_server.program);
    if (program.isEmpty()) {
        fail(tr("The program %1 was not found.").arg(m_server.program));
        return;
    }
    QProcessEnvironment environment = plainEnvironment();
    for (const QString& name : std::as_const(m_server.variables)) {
        environment.insert(name, m_secrets.value(name));
    }
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) +
                           u"/daylayer/mcp/"_s + m_server.id;
    core::makePrivateFolder(folder);
    m_process = new QProcess(this);
    m_process->setProcessEnvironment(environment);
    m_process->setWorkingDirectory(folder);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &McpConnection::readProgram);
    connect(m_process, &QProcess::readyReadStandardError, this, [this] {
        const QStringList lines =
            QString::fromUtf8(m_process->readAllStandardError()).split(u'\n', Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            note(line.trimmed());
        }
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            fail(tr("The program could not be started."));
        }
    });
    connect(m_process, &QProcess::finished, this,
            [this](int code) { fail(tr("The program ended (%1). See its log.").arg(code)); });
    m_process->start(program, m_server.arguments);
}

void McpConnection::readProgram() {
    m_rest += m_process->readAllStandardOutput();
    qsizetype start = 0;
    for (qsizetype end = m_rest.indexOf('\n'); end >= 0; end = m_rest.indexOf('\n', start)) {
        const QByteArray line = m_rest.sliced(start, end - start).trimmed();
        start = end + 1;
        if (!line.isEmpty() && m_client) {
            m_client->receive(line);
        }
    }
    m_rest.remove(0, start);
    if (m_rest.size() > kMaxMessage) {
        fail(tr("It sent more than Daylayer takes."));
    }
}

void McpConnection::send(const QByteArray& message) {
    if (m_server.isHttp()) {
        post(message);
    } else if (m_process != nullptr) {
        m_process->write(message + '\n');
    }
}

void McpConnection::post(const QByteArray& message, bool again) {
    // Kept with the server's address, which is checked again: it comes from a file.
    if (!core::isAllowedAddress(m_server.address)) {
        QMetaObject::invokeMethod(
            this,
            [this] { fail(tr("The address must start with https://, or be on this computer.")); },
            Qt::QueuedConnection);
        return;
    }
    if (!again && !m_grant.refresh.isEmpty() &&
        core::oauth::isOld(m_grant, QDateTime::currentDateTime())) {
        renew(message);
        return;
    }
    QNetworkRequest request{QUrl(m_server.address)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(kCall);
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_s);
    request.setRawHeader("Accept", "application/json, text/event-stream");
    if (!m_session.isEmpty()) {
        request.setRawHeader("Mcp-Session-Id", m_session);
    }
    if (m_client && !m_client->protocol().isEmpty()) {
        request.setRawHeader("MCP-Protocol-Version", m_client->protocol().toLatin1());
    }
    for (const QString& header : m_server.headers()) {
        const QByteArray value = m_secrets.value(header).trimmed().toUtf8();
        if (!value.contains('\n') && !value.contains('\r')) {
            request.setRawHeader(header.toLatin1(), value);
        }
    }
    if (!m_grant.access.isEmpty()) {
        request.setRawHeader("Authorization", "Bearer " + m_grant.access.toLatin1());
    }
    QNetworkReply* reply = m_network.post(request, message);
    reply->setParent(m_requests);
    answered(reply, message, again);
}

void McpConnection::answered(QNetworkReply* reply, const QByteArray& message, bool again) {
    const auto events = std::make_shared<core::McpEvents>();
    const auto size = std::make_shared<qsizetype>(0);
    connect(reply, &QNetworkReply::readyRead, this, [this, reply, events, size] {
        // Before what it says is read, as that may bring the next request.
        if (const QByteArray session = reply->rawHeader("Mcp-Session-Id"); !session.isEmpty()) {
            m_session = session;
        }
        if (!isStream(*reply)) {
            if (reply->bytesAvailable() > kMaxMessage) {
                reply->abort();
            }
            return;
        }
        const QByteArray bytes = reply->readAll();
        *size += bytes.size();
        if (*size > kMaxMessage) {
            reply->abort();
            return;
        }
        for (const QByteArray& event : events->feed(bytes)) {
            if (m_client) {
                m_client->receive(event);
            }
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, events, message, again] {
        reply->deleteLater();
        if (!again && sendsAgain(*reply, message)) {
            return;
        }
        // A request waits for an answer; a notification or an answer of ours does not.
        const QJsonObject sent = QJsonDocument::fromJson(message).object();
        finished(*reply, *events, sent.contains(u"id"_s) && sent.contains(u"method"_s));
    });
}

void McpConnection::finished(QNetworkReply& reply, core::McpEvents& events, bool request) {
    const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 401 || status == 403) {
        refused(status);
        return;
    }
    if (reply.error() != QNetworkReply::NoError || status < 200 || status >= 300) {
        if (request) {
            fail(status == 0 ? reply.errorString() : tr("It answered with error %1.").arg(status));
        }
        return;
    }
    if (const QByteArray session = reply.rawHeader("Mcp-Session-Id"); !session.isEmpty()) {
        m_session = session;
    }
    if (!m_client) {
        return;
    }
    if (isStream(reply)) {
        for (const QByteArray& message : events.feed(reply.readAll() + "\n\n")) {
            m_client->receive(message);
        }
    } else if (const QByteArray body = reply.readAll().trimmed(); !body.isEmpty()) {
        m_client->receive(body);
    }
}

bool McpConnection::sendsAgain(const QNetworkReply& reply, const QByteArray& message) {
    if (reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 401 ||
        m_grant.refresh.isEmpty()) {
        return false;
    }
    if (reply.request().rawHeader("Authorization") == "Bearer " + m_grant.access.toLatin1()) {
        renew(message);
    } else {
        post(message, true); // The tokens were renewed while it was on its way.
    }
    return true;
}

void McpConnection::refused(int status) {
    if (!m_server.header.isEmpty()) {
        fail(tr("It did not accept the header."));
    } else if (!m_server.signedIn) {
        fail(tr("It wants to know who you are. Press Sign in, or give it a token in a header."));
    } else if (status == 403) {
        fail(tr("Your account may not do this there. Sign in again if you gave it fewer rights."));
    } else {
        fail(tr("The sign-in has ended. Sign in again."));
    }
}

QNetworkRequest McpConnection::tokenRequest(const QString& address,
                                            const core::oauth::TokenRequest& what) {
    QNetworkRequest request{QUrl(address)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(kRenewal);
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/x-www-form-urlencoded"_s);
    request.setRawHeader("Accept", "application/json");
    if (!what.authorization.isEmpty()) {
        request.setRawHeader("Authorization", what.authorization);
    }
    return request;
}

void McpConnection::renew(const QByteArray& message) {
    m_waiting.append(message);
    if (std::exchange(m_renewing, true)) {
        return;
    }
    const core::oauth::TokenRequest wanted = core::oauth::refreshRequest(m_grant);
    QNetworkReply* reply = m_network.post(tokenRequest(m_grant.token, wanted), wanted.body);
    reply->setParent(m_requests);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        takeRenewed(*reply);
    });
}

// What it says when it refuses is not shown or logged: it may repeat a token.
void McpConnection::takeRenewed(QNetworkReply& reply) {
    m_renewing = false;
    const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 0) {
        fail(tr("The sign-in could not be renewed: %1").arg(reply.errorString()));
        return;
    }
    if (status != 200 ||
        !core::oauth::takeTokens(m_grant, reply.read(kMaxTokens), QDateTime::currentDateTime())) {
        fail(tr("The sign-in has ended. Sign in again."));
        return;
    }
    emit renewed(m_grant);
    const QList<QByteArray> waiting = std::exchange(m_waiting, {});
    for (const QByteArray& message : waiting) {
        post(message, true);
    }
}

void McpConnection::call(const QString& tool, const QJsonObject& arguments,
                         const core::McpClient::Done& done) {
    if (m_state != State::Running || !m_client) {
        done(tr("The server is not running."), false);
        return;
    }
    // Whichever comes first: the answer, or the end of patience.
    auto* patience = new QTimer(this);
    const auto open = std::make_shared<bool>(true);
    const auto once = [open, patience, done](const QString& text, bool ok) {
        if (std::exchange(*open, false)) {
            patience->stop();
            patience->deleteLater();
            done(text, ok);
        }
    };
    patience->setSingleShot(true);
    connect(patience, &QTimer::timeout, this,
            [once] { once(tr("The server did not answer in time."), false); });
    patience->start(kCall);
    m_client->call(tool, arguments, once);
}

void McpConnection::fail(const QString& problem) {
    if (m_state == State::Stopped || m_state == State::Failed) {
        return;
    }
    note(problem);
    m_problem = problem;
    m_state = State::Failed; // Before close(), which lets those who wait know.
    close();
    emit changed();
}

void McpConnection::stop() {
    m_state = State::Stopped;
    m_problem.clear();
    close();
    emit changed();
}

void McpConnection::close() {
    m_patience.stop();
    m_session.clear();
    m_rest.clear();
    m_secrets.clear();
    m_grant = {};
    m_waiting.clear();
    m_renewing = false;
    if (m_requests != nullptr) {
        // Later: one of its replies may be what called this.
        const QList<QNetworkReply*> replies = m_requests->findChildren<QNetworkReply*>();
        for (QNetworkReply* reply : replies) {
            reply->disconnect(this);
            reply->abort();
        }
        m_requests->deleteLater();
        m_requests = nullptr;
    }
    if (QProcess* process = std::exchange(m_process, nullptr); process != nullptr) {
        process->disconnect(this);
        process->closeWriteChannel(); // The polite way to end it.
        connect(process, &QProcess::finished, process, &QObject::deleteLater);
        if (process->state() == QProcess::NotRunning) {
            process->deleteLater();
        } else {
            QTimer::singleShot(kGoodbye, process, &QProcess::terminate);
            QTimer::singleShot(2 * kGoodbye, process, &QProcess::kill);
        }
    }
    if (m_client) {
        // Later, for the same reason.
        const std::shared_ptr<core::McpClient> old = std::move(m_client);
        QMetaObject::invokeMethod(
            this,
            [old, problem = m_problem] {
                old->end(problem.isEmpty() ? tr("The server was stopped.") : problem);
            },
            Qt::QueuedConnection);
    }
}

} // namespace daylayer::app
