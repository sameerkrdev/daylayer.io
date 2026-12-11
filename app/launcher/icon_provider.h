// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QIcon>
#include <QQuickImageProvider>

#include <algorithm>

namespace daylayer::app {

// App icons for the palette: "image://app-icon/<name>" with a name of the desktop's icon theme or
// the path of a picture.
class IconProvider : public QQuickImageProvider {
public:
    IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

    QPixmap requestPixmap(const QString& id, QSize* size, const QSize& requestedSize) override {
        constexpr int kDefaultSize = 32;
        const QSize wanted(
            std::max(1, requestedSize.width() > 0 ? requestedSize.width() : kDefaultSize),
            std::max(1, requestedSize.height() > 0 ? requestedSize.height() : kDefaultSize));
        QIcon icon = id.startsWith(u'/') ? QIcon(id) : QIcon::fromTheme(id);
        if (icon.isNull()) {
            icon = QIcon::fromTheme(QStringLiteral("application-x-executable"));
        }
        const QPixmap pixmap = icon.pixmap(wanted);
        if (size != nullptr) {
            *size = pixmap.size();
        }
        return pixmap;
    }
};

} // namespace daylayer::app
