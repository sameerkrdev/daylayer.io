// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QGuiApplication>
#include <QString>

namespace daylayer::app {

// While it lives, a window that is shown belongs to an app of its own in the dock, such as
// io.daylayer.Daylayer.Notes, whose .desktop file is one of data/apps/. The desktop learns the name
// when it first sees the window.
class AppIdentity {
public:
    explicit AppIdentity(const QString& name) : m_before(QGuiApplication::desktopFileName()) {
        QGuiApplication::setDesktopFileName(QStringLiteral(DAYLAYER_APP_ID ".") + name);
    }
    ~AppIdentity() { QGuiApplication::setDesktopFileName(m_before); }
    Q_DISABLE_COPY_MOVE(AppIdentity)

private:
    QString m_before;
};

// Whether an app is Daylayer or one of those; `id` with or without ".desktop".
[[nodiscard]] inline bool isOwnApp(const QString& id) {
    return id == QStringLiteral(DAYLAYER_APP_ID) ||
           id.startsWith(QStringLiteral(DAYLAYER_APP_ID "."));
}

} // namespace daylayer::app
