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
constexpr QLatin1StringView kRemoteInterface{"org.freedesktop.portal.RemoteDesktop"};
constexpr QLatin1StringView kSessionInterface{"org.freedesktop.portal.Session"};

constexpr uint kSourceMonitor = 1;
constexpr uint kSourceWindow = 2;
constexpr uint kCursorHidden = 1;
constexpr uint kCursorEmbedded = 2;
constexpr uint kPersistWhileRunning = 1;
constexpr uint kPersistUntilRevoked = 2;
constexpr uint kDevicePointer = 2;

QPoint pairOf(const QVariant& value) {
    if (!value.canConvert<QDBusArgument>()) {
        return {};
    }
    const auto arg = value.value<QDBusArgument>();
    int first = 0;
    int second = 0;
    arg.beginStructure();
    arg >> first >> second;
    arg.endStructure();
    return {first, second};
}

} // namespace

void ScreenCastSession::start(Kind kind, const QString& restoreToken, bool showCursor) {
    m_kind = kind;
    m_showCursor = showCursor;
    m_scrolls = false;
    create(restoreToken);
}

void ScreenCastSession::startWithScrolling(const QString& restoreToken) {
    m_kind = Kind::Monitor;
    m_showCursor = false;
    m_scrolls = true;
    create(restoreToken);
}

void ScreenCastSession::create(const QString& restoreToken) {
    const QVariantMap options{
        {QStringLiteral("session_handle_token"),
         QStringLiteral("daylayer") + QUuid::createUuid().toString(QUuid::Id128)}};
    auto* request = PortalRequest::call(m_scrolls ? kRemoteInterface : kInterface,
                                        QStringLiteral("CreateSession"), {options});
    connect(request, &PortalRequest::finished, this,
            [this, restoreToken](uint code, const QVariantMap& results) {
                m_session = objectPathOf(results.value(QStringLiteral("session_handle")));
                if (code != 0 || m_session.isEmpty()) {
                    emit failed(m_scrolls
                                    ? tr("This desktop does not let Daylayer scroll.")
                                    : tr("The desktop did not start a screen recording session."),
                                false);
                    return;
                }
                portalBus().connect(kService, m_session, kSessionInterface,
                                    QStringLiteral("Closed"), this, SLOT(onClosed()));
                if (m_scrolls) {
                    selectPointer(restoreToken);
                } else {
                    selectSources(restoreToken);
                }
            });
}

void ScreenCastSession::selectPointer(const QString& restoreToken) {
    QVariantMap options{{QStringLiteral("types"), kDevicePointer},
                        {QStringLiteral("persist_mode"), kPersistWhileRunning}};
    if (!restoreToken.isEmpty()) {
        options.insert(QStringLiteral("restore_token"), restoreToken);
    }
    auto* request = PortalRequest::call(kRemoteInterface, QStringLiteral("SelectDevices"),
                                        {QVariant::fromValue(QDBusObjectPath(m_session)), options});
    connect(request, &PortalRequest::finished, this, [this](uint code, const QVariantMap&) {
        if (code != 0) {
            emit failed(tr("This desktop does not let Daylayer scroll."), code == 1);
            close();
            return;
        }
        selectSources({});
    });
}

void ScreenCastSession::selectSources(const QString& restoreToken) {
    QVariantMap options{
        {QStringLiteral("types"), m_kind == Kind::Windows ? kSourceWindow : kSourceMonitor},
        {QStringLiteral("multiple"), m_kind != Kind::Monitor},
        {QStringLiteral("cursor_mode"), m_showCursor ? kCursorEmbedded : kCursorHidden}};
    if (m_kind != Kind::Windows && !m_scrolls) { // Else selectPointer() did.
        options.insert(QStringLiteral("persist_mode"), kPersistUntilRevoked);
    }
    if (m_kind != Kind::Windows && !restoreToken.isEmpty()) {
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
        m_scrolls ? kRemoteInterface : kInterface, QStringLiteral("Start"),
        {QVariant::fromValue(QDBusObjectPath(m_session)), QString(), QVariantMap()});
    connect(request, &PortalRequest::finished, this, [this](uint code, const QVariantMap& results) {
        if (code != 0) {
            emit failed(code == 1 ? tr("Screen recording cancelled.")
                                  : tr("The desktop did not share the screen."),
                        code == 1);
            close();
            return;
        }
        if (m_scrolls &&
            (results.value(QStringLiteral("devices")).toUInt() & kDevicePointer) == 0) {
            emit failed(tr("Daylayer may not scroll yet. Turn on \"Allow Remote Interaction\" in "
                           "the desktop's dialog, or scroll yourself."),
                        false);
            close();
            return;
        }
        opened(results);
    });
}

void ScreenCastSession::opened(const QVariantMap& results) {
    const auto list = results.value(QStringLiteral("streams")).value<QDBusArgument>();
    QList<Stream> streams;
    list.beginArray();
    while (!list.atEnd()) {
        Stream stream;
        QVariantMap properties;
        list.beginStructure();
        list >> stream.node >> properties;
        list.endStructure();
        const QPoint size = pairOf(properties.value(QStringLiteral("size")));
        if (m_kind != Kind::Windows) {
            stream.geometry = QRect(pairOf(properties.value(QStringLiteral("position"))),
                                    QSize(size.x(), size.y()));
        }
        streams.append(stream);
    }
    list.endArray();

    QDBusMessage call =
        QDBusMessage::createMethodCall(kService, QStringLiteral("/org/freedesktop/portal/desktop"),
                                       kInterface, QStringLiteral("OpenPipeWireRemote"));
    call.setArguments({QVariant::fromValue(QDBusObjectPath(m_session)), QVariantMap()});
    const QDBusMessage reply = portalBus().call(call);
    const auto remote = reply.arguments().value(0).value<QDBusUnixFileDescriptor>();
    if (streams.isEmpty() || !remote.isValid()) {
        emit failed(tr("The desktop did not provide a screen stream."), false);
        close();
        return;
    }
    emit started(remote, streams, results.value(QStringLiteral("restore_token")).toString());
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

void ScreenCastSession::notify(const QString& method, const QVariantList& arguments) {
    if (m_session.isEmpty() || !m_scrolls) {
        return;
    }
    QDBusMessage call = QDBusMessage::createMethodCall(
        kService, QStringLiteral("/org/freedesktop/portal/desktop"), kRemoteInterface, method);
    call.setArguments(QVariantList{QVariant::fromValue(QDBusObjectPath(m_session))} + arguments);
    portalBus().asyncCall(call);
}

void ScreenCastSession::point(uint node, const QPointF& position) {
    notify(QStringLiteral("NotifyPointerMotionAbsolute"),
           {QVariantMap(), node, position.x(), position.y()});
}

void ScreenCastSession::scroll(double distance, bool last) {
    notify(QStringLiteral("NotifyPointerAxis"),
           {QVariantMap{{QStringLiteral("finish"), last}}, 0.0, distance});
}

void ScreenCastSession::onClosed() {
    m_session.clear();
    emit closed();
}

} // namespace daylayer::platform
