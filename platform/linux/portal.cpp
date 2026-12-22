// SPDX-License-Identifier: GPL-3.0-or-later
#include "portal.h"

#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QFile>
#include <QUuid>

namespace daylayer::platform {

namespace {

constexpr QLatin1StringView kService{"org.freedesktop.portal.Desktop"};
constexpr QLatin1StringView kPath{"/org/freedesktop/portal/desktop"};
constexpr QLatin1StringView kConnectionName{"daylayer-portal"};
constexpr int kSettingTimeoutMs = 200;

} // namespace

QString portalRequestPath(const QString& uniqueName, const QString& token) {
    QString sender = uniqueName.startsWith(u':') ? uniqueName.sliced(1) : uniqueName;
    sender.replace(u'.', u'_');
    return kPath + QStringLiteral("/request/") + sender + u'/' + token;
}

QDBusConnection portalBus() {
    return QDBusConnection::connectToBus(QDBusConnection::SessionBus, kConnectionName);
}

bool registerPortalApp(const QString& appId, QString& error) {
    const QDBusConnection bus = portalBus();
    if (!bus.isConnected()) {
        error = QStringLiteral("No session D-Bus connection.");
        return false;
    }
    const QDBusMessage reply =
        bus.call(QDBusMessage::createMethodCall(
                     kService, kPath, QStringLiteral("org.freedesktop.host.portal.Registry"),
                     QStringLiteral("Register"))
                 << appId << QVariantMap());
    if (reply.type() == QDBusMessage::ErrorMessage) {
        error = reply.errorMessage();
        return false;
    }
    return true;
}

PortalRequest* PortalRequest::call(const QString& interface, const QString& method,
                                   QVariantList args) {
    auto* request = new PortalRequest;
    const QString token = QStringLiteral("daylayer") + QUuid::createUuid().toString(QUuid::Id128);
    QDBusConnection bus = portalBus();
    request->m_path = portalRequestPath(bus.baseService(), token);
    // Subscribe before calling so a fast Response cannot be missed.
    bus.connect(kService, request->m_path, QStringLiteral("org.freedesktop.portal.Request"),
                QStringLiteral("Response"), request, SLOT(onResponse(uint, QVariantMap)));

    QVariantMap options = args.isEmpty() ? QVariantMap() : args.takeLast().toMap();
    options.insert(QStringLiteral("handle_token"), token);
    args.append(options);
    QDBusMessage message = QDBusMessage::createMethodCall(kService, kPath, interface, method);
    message.setArguments(args);
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(message), request);
    connect(watcher, &QDBusPendingCallWatcher::finished, request, [request, watcher] {
        if (watcher->isError()) {
            request->finish(2, {{QStringLiteral("error"), watcher->error().message()}});
        }
        watcher->deleteLater();
    });
    return request;
}

void PortalRequest::onResponse(uint code, const QVariantMap& results) {
    finish(code, results);
}

void PortalRequest::finish(uint code, const QVariantMap& results) {
    if (m_path.isEmpty()) {
        return;
    }
    portalBus().disconnect(kService, m_path, QStringLiteral("org.freedesktop.portal.Request"),
                           QStringLiteral("Response"), this, SLOT(onResponse(uint, QVariantMap)));
    m_path.clear();
    emit finished(code, results);
    deleteLater();
}

bool animationsEnabled() {
    QDBusMessage call = QDBusMessage::createMethodCall(
        kService, kPath, QStringLiteral("org.freedesktop.portal.Settings"),
        QStringLiteral("ReadOne"));
    call << QStringLiteral("org.gnome.desktop.interface") << QStringLiteral("enable-animations");
    const QDBusMessage reply = portalBus().call(call, QDBus::Block, kSettingTimeoutMs);
    return reply.type() != QDBusMessage::ReplyMessage ||
           reply.arguments().value(0).value<QDBusVariant>().variant().toBool();
}

QString objectPathOf(const QVariant& value) {
    return value.metaType() == QMetaType::fromType<QDBusObjectPath>()
               ? value.value<QDBusObjectPath>().path()
               : value.toString();
}

namespace {

void askForFile(QObject* context, const QString& method, const QString& title,
                const QVariantMap& options, const std::function<void(const QList<QUrl>&)>& done,
                const std::function<void()>& closed) {
    auto* request = PortalRequest::call(QStringLiteral("org.freedesktop.portal.FileChooser"),
                                        method, {QString(), title, options});
    QObject::connect(request, &PortalRequest::finished, context,
                     [done, closed](uint code, const QVariantMap& results) {
                         const QStringList uris =
                             results.value(QStringLiteral("uris")).toStringList();
                         if (code == 0 && !uris.isEmpty()) {
                             done(QUrl::fromStringList(uris));
                         }
                         if (closed) {
                             closed();
                         }
                     });
}

std::function<void(const QList<QUrl>&)> first(const std::function<void(const QUrl&)>& done) {
    return [done](const QList<QUrl>& urls) { done(urls.constFirst()); };
}

} // namespace

void chooseFile(QObject* context, const QString& title, bool directory,
                const std::function<void(const QUrl&)>& done, const std::function<void()>& closed) {
    QVariantMap options;
    if (directory) {
        options.insert(QStringLiteral("directory"), true);
    }
    askForFile(context, QStringLiteral("OpenFile"), title, options, first(done), closed);
}

void chooseFiles(QObject* context, const QString& title,
                 const std::function<void(const QList<QUrl>&)>& done,
                 const std::function<void()>& closed) {
    askForFile(context, QStringLiteral("OpenFile"), title, {{QStringLiteral("multiple"), true}},
               done, closed);
}

void chooseSaveFile(QObject* context, const QString& title, const QString& name,
                    const QString& folder, const std::function<void(const QUrl&)>& done,
                    const std::function<void()>& closed) {
    QVariantMap options{{QStringLiteral("current_name"), name}};
    if (!folder.isEmpty()) {
        // Bytes with a zero at the end, as the portal wants paths.
        options.insert(QStringLiteral("current_folder"), QFile::encodeName(folder) + '\0');
    }
    askForFile(context, QStringLiteral("SaveFile"), title, options, first(done), closed);
}

} // namespace daylayer::platform
