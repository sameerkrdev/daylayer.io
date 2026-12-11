// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QCoreApplication>
#include <QFileInfo>
#include <QString>

namespace daylayer::app {

// A helper program: next to this one while developing, else where it is installed.
[[nodiscard]] inline QString helperPath(const QString& name) {
    const QString local = QCoreApplication::applicationDirPath() + u'/' + name;
    return QFileInfo(local).isExecutable() ? local
                                           : QStringLiteral(DAYLAYER_HELPER_DIR) + u'/' + name;
}

} // namespace daylayer::app
