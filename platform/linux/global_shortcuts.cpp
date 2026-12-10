// SPDX-License-Identifier: GPL-3.0-or-later
#include "global_shortcuts.h"

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QUuid>

#include <utility>

namespace daylayer::platform {

namespace {

constexpr QLatin1StringView kService{"org.freedesktop.portal.Desktop"};
constexpr QLatin1StringView kPath{"/org/freedesktop/portal/desktop"};
constexpr QLatin1StringView kInterface{"org.freedesktop.portal.GlobalShortcuts"};
constexpr QLatin1StringView kShortcutId{"toggle-palette"};

// The portal ties a registered app ID to one bus connection, so portal calls use their own.
constexpr QLatin1StringView kConnectionName{"daylayer-portal"};

QString newToken() {
    return QStringLiteral("daylayer") + QUuid::createUuid().toString(QUuid::Id128);
}

using Shortcut = std::pair<QString, QVariantMap>;

// The spec types session_handle as an object path; xdg-desktop-portal-gnome 50 sends a string.
QString pathOf(const QVariant& value) {
    return value.metaType() == QMetaType::fromType<QDBusObjectPath>()
               ? value.value<QDBusObjectPath>().path()
               : value.toString();
}

QString triggerOf(const QVariantMap& results) {
    const auto arg = results.value(QStringLiteral("shortcuts")).value<QDBusArgument>();
    QList<Shortcut> shortcuts;
    arg >> shortcuts;
    for (const auto& [id, properties] : shortcuts) {
        if (id == kShortcutId) {
            return properties.value(QStringLiteral("trigger_description")).toString();
        }
    }
    return {};
}

} // namespace

QString portalRequestPath(const QString& uniqueName, const QString& token) {
    QString sender = uniqueName.startsWith(u':') ? uniqueName.sliced(1) : uniqueName;
    sender.replace(u'.', u'_');
    return kPath + QStringLiteral("/request/") + sender + u'/' + token;
}

GlobalShortcuts::GlobalShortcuts(QString appId, QObject* parent)
    : QObject(parent), m_appId(std::move(appId)),
      m_bus(QDBusConnection::connectToBus(QDBusConnection::SessionBus, kConnectionName)) {
    qDBusRegisterMetaType<Shortcut>();
    qDBusRegisterMetaType<QList<Shortcut>>();
}

void GlobalShortcuts::start() {
    if (!m_bus.isConnected()) {
        emit unavailable(tr("No session D-Bus connection."));
        return;
    }
    // Must be the first portal call on this connection.
    const QDBusMessage reply =
        m_bus.call(QDBusMessage::createMethodCall(
                       kService, kPath, QStringLiteral("org.freedesktop.host.portal.Registry"),
                       QStringLiteral("Register"))
                   << m_appId << QVariantMap());
    if (reply.type() == QDBusMessage::ErrorMessage) {
        emit unavailable(tr("Could not register app ID %1: %2").arg(m_appId, reply.errorMessage()));
        return;
    }
    const QString token = newToken();
    const QVariantMap options{{QStringLiteral("handle_token"), token},
                              {QStringLiteral("session_handle_token"), newToken()}};
    callWithRequest(QStringLiteral("CreateSession"), {options}, token,
                    SLOT(onSessionCreated(uint, QVariantMap)));
}

bool GlobalShortcuts::callWithRequest(const QString& method, const QVariantList& args,
                                      const QString& token, const char* responseSlot) {
    // Subscribe before calling so a fast Response cannot be missed.
    m_bus.connect(kService, portalRequestPath(m_bus.baseService(), token),
                  QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
                  this, responseSlot);
    QDBusMessage call = QDBusMessage::createMethodCall(kService, kPath, kInterface, method);
    call.setArguments(args);
    const QDBusMessage reply = m_bus.call(call);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        emit unavailable(reply.errorMessage());
        return false;
    }
    return true;
}

void GlobalShortcuts::onSessionCreated(uint code, const QVariantMap& results) {
    m_session = pathOf(results.value(QStringLiteral("session_handle")));
    if (code != 0 || m_session.isEmpty()) {
        emit unavailable(tr("The portal did not create a shortcut session."));
        return;
    }
    m_bus.connect(kService, kPath, kInterface, QStringLiteral("Activated"), this,
                  SLOT(onActivated(QDBusObjectPath, QString, qulonglong, QVariantMap)));

    const QVariantMap properties{
        {QStringLiteral("description"), tr("Show or hide the Daylayer palette")},
        {QStringLiteral("preferred_trigger"), QStringLiteral("CTRL+ALT+space")}};
    const QList<Shortcut> shortcuts{{kShortcutId, properties}};
    const QString token = newToken();
    callWithRequest(QStringLiteral("BindShortcuts"),
                    {QVariant::fromValue(QDBusObjectPath(m_session)),
                     QVariant::fromValue(shortcuts), QString(),
                     QVariantMap{{QStringLiteral("handle_token"), token}}},
                    token, SLOT(onShortcutsBound(uint, QVariantMap)));
}

void GlobalShortcuts::onShortcutsBound(uint code, const QVariantMap& results) {
    if (code != 0) {
        emit unavailable(code == 1 ? tr("The shortcut was not approved.")
                                   : tr("The portal could not bind the shortcut."));
        return;
    }
    emit ready(triggerOf(results));
}

void GlobalShortcuts::onActivated(const QDBusObjectPath& session, const QString& shortcutId,
                                  qulonglong /*timestamp*/, const QVariantMap& options) {
    if (session.path() == m_session && shortcutId == kShortcutId) {
        emit activated(options.value(QStringLiteral("activation_token")).toString());
    }
}

} // namespace daylayer::platform
