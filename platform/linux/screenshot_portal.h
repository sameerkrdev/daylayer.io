// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QObject>

namespace daylayer::platform {

// Captures the whole desktop through the Screenshot portal, without the desktop's own capture
// UI. GNOME allows this once the user has answered its "Allow … to take screenshots?" dialog,
// which it shows only while a Daylayer window has focus.
class ScreenshotPortal : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    // True when the permission store says the user allowed screenshots for `appId`.
    [[nodiscard]] static bool isAllowed(const QString& appId);

    // Asynchronous; ends with captured() or failed().
    void capture();

signals:
    void captured(const QImage& image);
    void failed(const QString& reason);
};

} // namespace daylayer::platform
