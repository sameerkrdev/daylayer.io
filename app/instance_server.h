// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ipc/request.h"

#include <QLocalServer>
#include <QLockFile>
#include <QObject>
#include <QString>

#include <cstdint>
#include <memory>

class QLocalSocket;

namespace daylayer::app {

// Per-user local socket of the running instance, in $XDG_RUNTIME_DIR/daylayer (ADR 0003).
class InstanceServer : public QObject {
    Q_OBJECT

public:
    enum class ListenResult : std::uint8_t { Listening, AlreadyRunning, Failed };

    explicit InstanceServer(QObject* parent = nullptr);

    // On Failed, error describes why.
    ListenResult listen(QString& error);

    // Sends a request to the running instance. Returns false with error set if no instance
    // answered.
    static bool send(const core::Request& request, QString& error);

    // The private folder for sockets; empty if it is missing or cannot be made private.
    [[nodiscard]] static QString runtimeDir();
    [[nodiscard]] static bool peerIsCurrentUser(const QLocalSocket& socket);

signals:
    void toggleRequested(const QString& activationToken);
    void openRequested(const QString& activationToken);
    void runRequested(const QString& command, const QMap<QString, QString>& arguments,
                      const QString& activationToken);

private:
    void handleConnection();

    std::unique_ptr<QLockFile> m_lock;
    QLocalServer m_server;
};

} // namespace daylayer::app
