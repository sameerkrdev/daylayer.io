// SPDX-License-Identifier: GPL-3.0-or-later
#include "global_shortcuts.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCall>
#include <QUuid>

#include <utility>

namespace daylayer::platform {

namespace {

constexpr QLatin1StringView kInterface{"org.freedesktop.portal.GlobalShortcuts"};

using PortalShortcut = std::pair<QString, QVariantMap>;

QVariantMap triggersOf(const QDBusArgument& arg) {
    QList<PortalShortcut> shortcuts;
    arg >> shortcuts;
    QVariantMap triggers;
    for (const auto& [id, properties] : shortcuts) {
        triggers.insert(id, properties.value(QStringLiteral("trigger_description")));
    }
    return triggers;
}

} // namespace

GlobalShortcuts::GlobalShortcuts(QList<Shortcut> shortcuts, QObject* parent)
    : QObject(parent), m_shortcuts(std::move(shortcuts)) {
    qDBusRegisterMetaType<PortalShortcut>();
    qDBusRegisterMetaType<QList<PortalShortcut>>();
}

void GlobalShortcuts::start() {
    m_wanted = true;
    const QVariantMap options{
        {QStringLiteral("session_handle_token"),
         QStringLiteral("daylayer") + QUuid::createUuid().toString(QUuid::Id128)}};
    auto* request = PortalRequest::call(kInterface, QStringLiteral("CreateSession"), {options});
    connect(request, &PortalRequest::finished, this, [this](uint code, const QVariantMap& results) {
        m_session = objectPathOf(results.value(QStringLiteral("session_handle")));
        if (code != 0 || m_session.isEmpty()) {
            emit unavailable(tr("The portal did not create a shortcut session."));
            return;
        }
        if (!m_wanted) { // stop() came while the session was made.
            stop();
            return;
        }
        bind();
    });
}

void GlobalShortcuts::rebind(const QList<Shortcut>& shortcuts) {
    m_previous = m_shortcuts;
    m_shortcuts = shortcuts;
    restart();
}

// The portal binds shortcuts once per session.
void GlobalShortcuts::restart() {
    stop();
    start();
}

void GlobalShortcuts::stop() {
    m_wanted = false;
    if (!m_session.isEmpty()) {
        portalBus().asyncCall(QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.portal.Desktop"), m_session,
            QStringLiteral("org.freedesktop.portal.Session"), QStringLiteral("Close")));
        m_session.clear();
    }
}

void GlobalShortcuts::bind() {
    portalBus().connect(QStringLiteral("org.freedesktop.portal.Desktop"),
                        QStringLiteral("/org/freedesktop/portal/desktop"), kInterface,
                        QStringLiteral("Activated"), this,
                        SLOT(onActivated(QDBusObjectPath, QString, qulonglong, QVariantMap)));
    portalBus().connect(QStringLiteral("org.freedesktop.portal.Desktop"),
                        QStringLiteral("/org/freedesktop/portal/desktop"), kInterface,
                        QStringLiteral("ShortcutsChanged"), this,
                        SLOT(onShortcutsChanged(QDBusMessage)));

    QList<PortalShortcut> shortcuts;
    for (const Shortcut& shortcut : std::as_const(m_shortcuts)) {
        shortcuts.append({shortcut.id,
                          {{QStringLiteral("description"), shortcut.description},
                           {QStringLiteral("preferred_trigger"), shortcut.preferredTrigger}}});
    }
    auto* request = PortalRequest::call(kInterface, QStringLiteral("BindShortcuts"),
                                        {QVariant::fromValue(QDBusObjectPath(m_session)),
                                         QVariant::fromValue(shortcuts), QString(), QVariantMap()});
    connect(request, &PortalRequest::finished, this, [this](uint code, const QVariantMap& results) {
        if (code != 0) {
            if (!m_previous.isEmpty()) {
                m_shortcuts = std::exchange(m_previous, {});
                restart();
            }
            emit unavailable(code == 1 ? tr("The shortcuts were not approved.")
                                       : tr("The portal could not bind the shortcuts."));
            return;
        }
        m_previous.clear();
        emit ready(triggersOf(results.value(QStringLiteral("shortcuts")).value<QDBusArgument>()));
    });
}

void GlobalShortcuts::onActivated(const QDBusObjectPath& session, const QString& shortcutId,
                                  qulonglong /*timestamp*/, const QVariantMap& options) {
    if (session.path() == m_session) {
        emit activated(shortcutId, options.value(QStringLiteral("activation_token")).toString());
    }
}

void GlobalShortcuts::onShortcutsChanged(const QDBusMessage& message) {
    const QVariantList arguments = message.arguments();
    if (arguments.size() == 2 && !m_session.isEmpty() &&
        arguments.first().value<QDBusObjectPath>().path() == m_session) {
        emit ready(triggersOf(arguments.last().value<QDBusArgument>()));
    }
}

} // namespace daylayer::platform
