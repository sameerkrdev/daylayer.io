// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "companion.h"
#include "core/desktop/idle_apps.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>

namespace daylayer::app {

// What depends on the app in front, as the companion tells it: Auto Quit (SYS-058) and resting
// Daylayer's keys while an app fills the screen (SYS-062). Both are off until the user turns them
// on, and the companion is only asked then.
class FrontWatch : public QObject {
    Q_OBJECT

public:
    explicit FrontWatch(Companion& companion);

    // Reads the settings again.
    void update();
    [[nodiscard]] bool keysRest() const { return m_keysRest; }
    // Turns Auto Quit on or off for an app, for the palette.
    [[nodiscard]] static bool quitsByItself(const QString& desktopId, const QString& name);
    QString setQuitsByItself(const QString& desktopId, const QString& name, bool on);

signals:
    void keysRestChanged();

private:
    using Windows = QList<Companion::Window>;

    void onFront(const QString& desktopId, bool fullscreen);
    void look();
    void quitIdle(const Windows& windows);
    void askToClose(const QStringList& apps, const Windows& windows);

    Companion& m_companion;
    core::IdleApps m_idle;
    QElapsedTimer m_time; // Stands still while the computer sleeps.
    QTimer m_look;
    QHash<QString, int> m_rules; // Minutes by .desktop file name.
    bool m_fullscreen = false;
    bool m_keysRest = false;
};

} // namespace daylayer::app
