// SPDX-License-Identifier: GPL-3.0-or-later
#include "instance_server.h"

#include <QDir>
#include <QFile>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QTimer>

#include <sys/socket.h>
#include <unistd.h>

namespace daylayer::app {

namespace {

constexpr int kClientTimeoutMs = 2000;

QString socketPath(const QString& dir) {
    return dir + QStringLiteral("/daylayer.sock");
}

} // namespace

QString InstanceServer::runtimeDir() {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (base.isEmpty()) {
        return {};
    }
    QString dir = base + QStringLiteral("/daylayer");
    if (!QDir().mkpath(dir) ||
        !QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        return {};
    }
    return dir;
}

// shortcut: Linux only (SO_PEERCRED); add getpeereid/LOCAL_PEERCRED for macOS in M7.
bool InstanceServer::peerIsCurrentUser(const QLocalSocket& socket) {
    ucred cred{};
    socklen_t len = sizeof(cred);
    const auto fd = static_cast<int>(socket.socketDescriptor());
    return getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &cred, &len) == 0 && cred.uid == getuid();
}

InstanceServer::InstanceServer(QObject* parent) : QObject(parent) {
    connect(&m_server, &QLocalServer::newConnection, this, &InstanceServer::handleConnection);
}

InstanceServer::ListenResult InstanceServer::listen(QString& error) {
    const QString dir = runtimeDir();
    if (dir.isEmpty()) {
        error = tr("No private runtime directory ($XDG_RUNTIME_DIR) is available.");
        return ListenResult::Failed;
    }
    // The lock decides which process owns the socket, so a stale socket is safe to remove.
    m_lock = std::make_unique<QLockFile>(dir + QStringLiteral("/daylayer.lock"));
    if (!m_lock->tryLock(0)) {
        return ListenResult::AlreadyRunning;
    }
    QLocalServer::removeServer(socketPath(dir));
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(socketPath(dir))) {
        error = m_server.errorString();
        return ListenResult::Failed;
    }
    return ListenResult::Listening;
}

void InstanceServer::handleConnection() {
    while (QLocalSocket* socket = m_server.nextPendingConnection()) {
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        if (!peerIsCurrentUser(*socket)) {
            socket->abort();
            continue;
        }
        QTimer::singleShot(kClientTimeoutMs, socket, &QLocalSocket::abort);
        connect(socket, &QLocalSocket::readyRead, socket, [this, socket] {
            if (!socket->canReadLine() && socket->bytesAvailable() < core::kMaxRequestLine) {
                return;
            }
            const auto request = core::parseRequest(socket->readLine(core::kMaxRequestLine + 1));
            socket->write(request ? "ok\n" : "error\n");
            socket->disconnectFromServer();
            if (request) {
                switch (request->action) {
                case core::Action::Open:
                    emit openRequested(request->activationToken);
                    break;
                case core::Action::Run:
                    emit runRequested(request->command, request->arguments,
                                      request->activationToken);
                    break;
                case core::Action::Toggle:
                    emit toggleRequested(request->activationToken);
                    break;
                }
            }
        });
    }
}

bool InstanceServer::send(const core::Request& request, QString& error) {
    const QString dir = runtimeDir();
    QLocalSocket socket;
    if (!dir.isEmpty()) {
        socket.connectToServer(socketPath(dir));
    }
    if (!socket.waitForConnected(kClientTimeoutMs)) {
        error = tr("Daylayer is not running. Start it with: daylayer");
        return false;
    }
    socket.write(core::formatRequest(request));
    if (!socket.waitForReadyRead(kClientTimeoutMs) || socket.readLine() != "ok\n") {
        error = tr("Daylayer did not accept the request.");
        return false;
    }
    return true;
}

} // namespace daylayer::app
