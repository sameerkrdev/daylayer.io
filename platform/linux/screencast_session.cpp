// SPDX-License-Identifier: GPL-3.0-or-later
#include "screencast_session.h"

#include "portal.h"

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCall>
#include <QUuid>

namespace daylayer::platform {

namespace {

constexpr QLatin1StringView kService{"org.freedesktop.portal.Desktop"};
constexpr QLatin1StringView kInterface{"org.freedesktop.portal.ScreenCast"};
constexpr QLatin1StringView kSessionInterface{"org.freedesktop.portal.Session"};

constexpr uint kSourceMonitor = 1;
constexpr uint kCursorHidden = 1;
constexpr uint kCursorEmbedded = 2;
constexpr uint kPersistUntilRevoked = 2;

QPoint pairOf(const QVariant& value) {
    const auto arg = value.value<QDBusArgument>();
    int first = 0;
    int second = 0;
    arg.beginStructure();
    arg >> first >> second;
    arg.endStructure();
    return {first, second};
}

} // namespace

void ScreenCastSession::start(const QString& restoreToken, bool showCursor) {
    m_showCursor = showCursor;
    const QVariantMap options{
        {QStringLiteral("session_handle_token"),
         QStringLiteral("daylayer") + QUuid::createUuid().toString(QUuid::Id128)}};
    auto* request = PortalRequest::call(kInterface, QStringLiteral("CreateSession"), {options});
    connect(request, &PortalRequest::finished, this,
            [this, restoreToken](uint code, const QVariantMap& results) {
                m_session = objectPathOf(results.value(QStringLiteral("session_handle")));
                if (code != 0 || m_session.isEmpty()) {
                    emit failed(tr("The desktop did not start a screen recording session."), false);
                    return;
                }
                portalBus().connect(kService, m_session, kSessionInterface,
                                    QStringLiteral("Closed"), this, SLOT(onClosed()));
                selectSources(restoreToken);
            });
}

void ScreenCastSession::selectSources(const QString& restoreToken) {
    QVariantMap options{
        {QStringLiteral("types"), kSourceMonitor},
        {QStringLiteral("multiple"), false},
        {QStringLiteral("cursor_mode"), m_showCursor ? kCursorEmbedded : kCursorHidden},
        {QStringLiteral("persist_mode"), kPersistUntilRevoked}};
    if (!restoreToken.isEmpty()) {
        options.insert(QStringLiteral("restore_token"), restoreToken);
    }
    auto* request = PortalRequest::call(kInterface, QStringLiteral("SelectSources"),
                                        {QVariant::fromValue(QDBusObjectPath(m_session)), options});
    connect(request, &PortalRequest::finished, this, [this](uint code, const QVariantMap&) {
        if (code != 0) {
            emit failed(tr("The desktop refused the recording source."), code == 1);
            close();
            return;
        }
        startStream();
    });
}

void ScreenCastSession::startStream() {
    auto* request = PortalRequest::call(
        kInterface, QStringLiteral("Start"),
        {QVariant::fromValue(QDBusObjectPath(m_session)), QString(), QVariantMap()});
    connect(request, &PortalRequest::finished, this, [this](uint code, const QVariantMap& results) {
        if (code != 0) {
            emit failed(code == 1 ? tr("Screen recording cancelled.")
                                  : tr("The desktop did not share the screen."),
                        code == 1);
            close();
            return;
        }
        opened(results);
    });
}

void ScreenCastSession::opened(const QVariantMap& results) {
    const auto streams = results.value(QStringLiteral("streams")).value<QDBusArgument>();
    uint node = 0;
    QVariantMap properties;
    streams.beginArray();
    if (!streams.atEnd()) {
        streams.beginStructure();
        streams >> node >> properties;
        streams.endStructure();
    }
    streams.endArray();

    QDBusMessage call =
        QDBusMessage::createMethodCall(kService, QStringLiteral("/org/freedesktop/portal/desktop"),
                                       kInterface, QStringLiteral("OpenPipeWireRemote"));
    call.setArguments({QVariant::fromValue(QDBusObjectPath(m_session)), QVariantMap()});
    const QDBusMessage reply = portalBus().call(call);
    const auto remote = reply.arguments().value(0).value<QDBusUnixFileDescriptor>();
    if (node == 0 || !remote.isValid()) {
        emit failed(tr("The desktop did not provide a screen stream."), false);
        close();
        return;
    }
    const QRect geometry(pairOf(properties.value(QStringLiteral("position"))),
                         QSize(pairOf(properties.value(QStringLiteral("size"))).x(),
                               pairOf(properties.value(QStringLiteral("size"))).y()));
    emit started(remote, node, geometry, results.value(QStringLiteral("restore_token")).toString());
}

void ScreenCastSession::close() {
    if (m_session.isEmpty()) {
        return;
    }
    portalBus().disconnect(kService, m_session, kSessionInterface, QStringLiteral("Closed"), this,
                           SLOT(onClosed()));
    portalBus().asyncCall(QDBusMessage::createMethodCall(kService, m_session, kSessionInterface,
                                                         QStringLiteral("Close")));
    m_session.clear();
}

void ScreenCastSession::onClosed() {
    m_session.clear();
    emit closed();
}

} // namespace daylayer::platform
