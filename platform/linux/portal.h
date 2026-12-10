// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusConnection>
#include <QObject>
#include <QVariantMap>

namespace daylayer::platform {

// Request object path the portal uses for a call made with handle_token `token`.
[[nodiscard]] QString portalRequestPath(const QString& uniqueName, const QString& token);

// The session bus connection used for all portal calls. The portal ties a registered app ID to
// one bus connection, so portal calls share this one.
[[nodiscard]] QDBusConnection portalBus();

// Registers the app ID for an unsandboxed app. GNOME only accepts IDs with an installed
// .desktop file. Must be the first portal call; returns false and sets `error` on failure.
bool registerPortalApp(const QString& appId, QString& error);

// One portal method call that answers through an org.freedesktop.portal.Request object.
// finished() is emitted exactly once, then the object deletes itself.
class PortalRequest : public QObject {
    Q_OBJECT

public:
    // `args` must end with the options map; handle_token is added to it.
    static PortalRequest* call(const QString& interface, const QString& method, QVariantList args);

signals:
    // code: 0 success, 1 cancelled by the user, 2 other failure (also D-Bus errors).
    void finished(uint code, const QVariantMap& results);

private slots:
    void onResponse(uint code, const QVariantMap& results);

private: // NOLINT(readability-redundant-access-specifiers)
    PortalRequest() = default;
    void finish(uint code, const QVariantMap& results);

    QString m_path;
};

// session_handle is an object path in the spec; xdg-desktop-portal-gnome 50 sends a string.
[[nodiscard]] QString objectPathOf(const QVariant& value);

} // namespace daylayer::platform
