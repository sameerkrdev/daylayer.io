// SPDX-License-Identifier: GPL-3.0-or-later
#include "screenshot_portal.h"

#include "portal.h"

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QFile>
#include <QUrl>

namespace daylayer::platform {

namespace {
using Permissions = QMap<QString, QStringList>;
} // namespace

bool ScreenshotPortal::isAllowed(const QString& appId) {
    qDBusRegisterMetaType<Permissions>();
    const QLatin1StringView store{"org.freedesktop.impl.portal.PermissionStore"};
    const QDBusMessage reply =
        portalBus().call(QDBusMessage::createMethodCall(
                             store, QStringLiteral("/org/freedesktop/impl/portal/PermissionStore"),
                             store, QStringLiteral("Lookup"))
                         << QStringLiteral("screenshot") << QStringLiteral("screenshot"));
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        return false; // No table yet: nobody has answered the dialog.
    }
    const auto permissions = qdbus_cast<Permissions>(reply.arguments().constFirst());
    return permissions.value(appId).contains(QStringLiteral("yes"));
}

void ScreenshotPortal::capture() {
    auto* request = PortalRequest::call(
        QStringLiteral("org.freedesktop.portal.Screenshot"), QStringLiteral("Screenshot"),
        {QString(), QVariantMap{{QStringLiteral("interactive"), false}}});
    connect(request, &PortalRequest::finished, this, [this](uint code, const QVariantMap& results) {
        if (code != 0) {
            emit failed(code == 1 ? tr("Screenshot cancelled.")
                                  : tr("The desktop refused the screenshot."));
            return;
        }
        const QString path = QUrl(results.value(QStringLiteral("uri")).toString()).toLocalFile();
        const QImage image(path);
        // The portal saves every capture in the user's Pictures folder. This full-desktop
        // file only exists because Daylayer asked for it; Daylayer saves its own crop.
        if (!path.isEmpty()) {
            QFile::remove(path);
        }
        if (image.isNull()) {
            emit failed(tr("Could not read the screenshot."));
            return;
        }
        emit captured(image);
    });
}

} // namespace daylayer::platform
