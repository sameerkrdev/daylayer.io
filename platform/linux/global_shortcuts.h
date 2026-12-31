// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "portal.h"

#include <QObject>
#include <QVariantMap>

class QDBusMessage;
class QDBusObjectPath;

namespace daylayer::platform {

// Binds Daylayer's shortcuts through the XDG GlobalShortcuts portal. Call registerPortalApp()
// first: GNOME requires a registered app ID.
class GlobalShortcuts : public QObject {
    Q_OBJECT

public:
    struct Shortcut {
        QString id;
        QString description;
        QString preferredTrigger;
        bool operator==(const Shortcut&) const = default;
    };

    explicit GlobalShortcuts(QList<Shortcut> shortcuts, QObject* parent = nullptr);

    // Asynchronous; ends with ready() or unavailable().
    void start();
    // Asks for `shortcuts` in place of the ones so far. If the user refuses, those come back.
    void rebind(const QList<Shortcut>& shortcuts);
    // Lets go of every shortcut, as when the companion takes them over (ADR 0014).
    void stop();

signals:
    // Trigger descriptions by shortcut id, as the desktop reports them.
    void ready(const QVariantMap& triggers);
    void unavailable(const QString& reason);
    void activated(const QString& shortcutId, const QString& activationToken);

private slots:
    void onActivated(const QDBusObjectPath& session, const QString& shortcutId,
                     qulonglong timestamp, const QVariantMap& options);

    // The user changed the keys in the desktop's settings.
    void onShortcutsChanged(const QDBusMessage& message);

private: // NOLINT(readability-redundant-access-specifiers)
    void bind();
    void restart();

    QList<Shortcut> m_shortcuts;
    QList<Shortcut> m_previous; // While others are asked for.
    QString m_session;
    bool m_wanted = false; // Between start() and stop().
};

} // namespace daylayer::platform
