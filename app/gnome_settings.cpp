// SPDX-License-Identifier: GPL-3.0-or-later
#include "gnome_settings.h"

#include <QDBusConnection>

#include <algorithm>
#include <array>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

GnomeSettings::GnomeSettings(QObject* parent) : QObject(parent) {
    m_wait.setSingleShot(true);
    m_wait.setInterval(250ms); // GNOME writes several values for one change.
    connect(&m_wait, &QTimer::timeout, this,
            [this] { emit changed(std::exchange(m_paths, QStringList())); });
    QDBusConnection::sessionBus().connect(QString(), u"/ca/desrt/dconf/Writer/user"_s,
                                          u"ca.desrt.dconf.Writer"_s, u"Notify"_s, this,
                                          SLOT(onNotify(QString, QStringList, QString)));
}

bool GnomeSettings::hasKeys(const QStringList& paths) {
    static constexpr std::array kPlaces{
        "/org/gnome/desktop/wm/keybindings/"_L1, "/org/gnome/shell/keybindings/"_L1,
        "/org/gnome/mutter/keybindings/"_L1, "/org/gnome/mutter/wayland/keybindings/"_L1,
        "/org/gnome/settings-daemon/plugins/media-keys/"_L1};
    return std::ranges::any_of(paths, [](const QString& path) {
        return std::ranges::any_of(kPlaces, [&path](QLatin1StringView place) {
            // A reset of a folder above it changes them too.
            return path.startsWith(place) || (path.endsWith(u'/') && place.startsWith(path));
        });
    });
}

void GnomeSettings::onNotify(const QString& prefix, const QStringList& changes,
                             const QString& /*tag*/) {
    for (const QString& change : changes) {
        m_paths.append(prefix + change);
    }
    m_wait.start();
}

} // namespace daylayer::app
