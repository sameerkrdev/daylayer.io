// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/tools/tool_server.h"

#include "ai/tools/ai_tools.h"
#include "core/ai/tools/mcp.h"
#include "instance_server.h"

#include <QCoreApplication>
#include <QFile>
#include <QLocalSocket>
#include <QPointer>
#include <QSocketNotifier>
#include <QTextStream>

#include <unistd.h>

#include <array>
#include <memory>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxLine = 1'000'000;
constexpr int kMostClients = 16;
constexpr int kPatienceMs = 2000;

QString socketPath() {
    const QString dir = InstanceServer::runtimeDir();
    return dir.isEmpty() ? QString() : dir + u"/mcp.sock"_s;
}

} // namespace

ToolServer::ToolServer(AiTools& tools, QObject* parent) : QObject(parent), m_tools(tools) {
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    connect(&m_server, &QLocalServer::newConnection, this, &ToolServer::welcome);
    connect(&m_tools, &AiTools::changed, this, &ToolServer::update);
    update();
}

void ToolServer::update() {
    const bool wanted = m_tools.on() && m_tools.shares();
    if (wanted == m_server.isListening()) {
        return;
    }
    if (!wanted) {
        m_server.close();
        const QList<QLocalSocket*> clients = m_server.findChildren<QLocalSocket*>();
        for (QLocalSocket* client : clients) {
            client->abort();
        }
        return;
    }
    const QString path = socketPath();
    if (!path.isEmpty()) {
        QLocalServer::removeServer(path); // Only one Daylayer runs (InstanceServer's lock).
        if (!m_server.listen(path)) {
            qWarning() << "Could not open the socket for daylayer mcp.";
        }
    }
}

void ToolServer::welcome() {
    while (QLocalSocket* socket = m_server.nextPendingConnection()) {
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        if (!InstanceServer::peerIsCurrentUser(*socket) ||
            m_server.findChildren<QLocalSocket*>().size() > kMostClients) {
            socket->abort();
            continue;
        }
        const auto host = std::make_shared<core::McpHost>(
            core::McpHost::Offer{.tools = [this] { return m_tools.sharedTools(); },
                                 .call =
                                     [this](const core::AiTool& tool, const QJsonObject& arguments,
                                            const QString& client,
                                            const core::McpHost::Answer& answer) {
                                         m_tools.callShared(tool, arguments, client, answer);
                                     },
                                 .send =
                                     [client = QPointer(socket)](const QByteArray& message) {
                                         if (!client.isNull()) {
                                             client->write(message + '\n');
                                         }
                                     }},
            QCoreApplication::applicationVersion());
        connect(socket, &QLocalSocket::readyRead, socket, [socket, host] {
            while (socket->canReadLine()) {
                const QByteArray line = socket->readLine().trimmed();
                if (!line.isEmpty()) {
                    host->receive(line);
                }
            }
            if (socket->bytesAvailable() > kMaxLine) {
                socket->abort();
            }
        });
    }
}

int runToolProxy() {
    return passStandardIo(socketPath(),
                          u"Daylayer does not answer other programs. Start it, and turn this on "
                          "in its settings, AI answers, Daylayer for other AI programs."_s);
}

int passStandardIo(const QString& path, const QString& unreachable) {
    QLocalSocket socket;
    if (!path.isEmpty()) {
        socket.connectToServer(path);
    }
    if (!socket.waitForConnected(kPatienceMs)) {
        QTextStream(stderr) << unreachable << '\n';
        return 1;
    }
    // Nothing but messages may go to standard output.
    QFile output;
    if (!output.open(STDOUT_FILENO, QIODevice::WriteOnly | QIODevice::Unbuffered)) {
        return 1;
    }
    const auto pass = [&socket, &output] { output.write(socket.readAll()); };
    QObject::connect(&socket, &QLocalSocket::readyRead, &socket, pass);
    QObject::connect(&socket, &QLocalSocket::disconnected, qApp, &QCoreApplication::quit);
    QSocketNotifier input(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&input, &QSocketNotifier::activated, &socket, [&socket, &input] {
        std::array<char, 65536> bytes{};
        const ssize_t got = ::read(STDIN_FILENO, bytes.data(), bytes.size());
        if (got > 0) {
            socket.write(bytes.data(), got);
        } else {
            input.setEnabled(false);
            socket.disconnectFromServer(); // Once everything is written.
        }
    });
    return QCoreApplication::exec();
}

} // namespace daylayer::app
