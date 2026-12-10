// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusConnection>
#include <QObject>
#include <QVariantMap>

class QDBusObjectPath;

namespace daylayer::platform {

// Request object path the portal uses for a call made with handle_token `token`.
[[nodiscard]] QString portalRequestPath(const QString& uniqueName, const QString& token);

// Binds the palette shortcut through the XDG GlobalShortcuts portal. GNOME requires the app
// ID to be registered first, and only accepts IDs with an installed .desktop file.
class GlobalShortcuts : public QObject {
    Q_OBJECT

public:
    explicit GlobalShortcuts(QString appId, QObject* parent = nullptr);

    // Asynchronous; ends with ready() or unavailable().
    void start();

signals:
    void ready(const QString& triggerDescription);
    void unavailable(const QString& reason);
    void activated(const QString& activationToken);

private slots:
    void onSessionCreated(uint code, const QVariantMap& results);
    void onShortcutsBound(uint code, const QVariantMap& results);
    void onActivated(const QDBusObjectPath& session, const QString& shortcutId,
                     qulonglong timestamp, const QVariantMap& options);

    // Qt's "slots" expands to nothing, so the check sees two private sections.
private: // NOLINT(readability-redundant-access-specifiers)
    bool callWithRequest(const QString& method, const QVariantList& args, const QString& token,
                         const char* responseSlot);

    QString m_appId;
    QDBusConnection m_bus;
    QString m_session;
};

} // namespace daylayer::platform
