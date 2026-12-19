// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QCoreApplication>
#include <QFileInfo>
#include <QProcess>
#include <QString>

#include <fcntl.h>
#include <unistd.h>

namespace daylayer::app {

// A helper program: next to this one while developing, else where it is installed.
[[nodiscard]] inline QString helperPath(const QString& name) {
    const QString local = QCoreApplication::applicationDirPath() + u'/' + name;
    return QFileInfo(local).isExecutable() ? local
                                           : QStringLiteral(DAYLAYER_HELPER_DIR) + u'/' + name;
}

// Hands `process`, when it starts, the portal's PipeWire connection as fd 3, where
// daylayer-recorder looks for it.
inline void passRemote(QProcess& process, int fd) {
    process.setChildProcessModifier([fd] {
        // In the child after fork, without CLOEXEC.
        constexpr int kRemoteFd = 3;
        if (fd == kRemoteFd) {
            ::fcntl(fd, F_SETFD, 0);
        } else {
            ::dup2(fd, kRemoteFd);
        }
    });
}

} // namespace daylayer::app
