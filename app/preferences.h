// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QSettings>
#include <QString>
#include <QVariant>

namespace daylayer::app::preferences {

// User preferences are written by qml/Preferences.qml (QML Settings, category "preferences").
// C++ reads the same QSettings keys here; each fallback must match the default in that file.
inline QVariant value(const char* key, const QVariant& fallback) {
    return QSettings().value(QStringLiteral("preferences/") + QLatin1StringView(key), fallback);
}

inline bool screenshotEnabled() {
    return value("screenshotEnabled", true).toBool();
}
inline bool recordingEnabled() {
    return value("recordingEnabled", true).toBool();
}
inline bool screenshotCopy() {
    return value("screenshotCopy", true).toBool();
}
inline bool screenshotSave() {
    return value("screenshotSave", true).toBool();
}
inline bool screenshotCursor() {
    return value("screenshotCursor", false).toBool();
}
inline bool screenshotToolbar() {
    return value("screenshotToolbar", false).toBool();
}
inline bool recordingCursor() {
    return value("recordingCursor", true).toBool();
}
// Empty means the default folder.
inline QString screenshotFolder() {
    return value("screenshotFolder", QString()).toString();
}
inline QString recordingFolder() {
    return value("recordingFolder", QString()).toString();
}
// "auto" or "software".
inline QString recordingEncoder() {
    return value("recordingEncoder", QStringLiteral("auto")).toString();
}
inline int recordingQuality() {
    return value("recordingQuality", 23).toInt();
}

} // namespace daylayer::app::preferences
