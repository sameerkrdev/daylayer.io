// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariant>

namespace daylayer::app::preferences {

// User preferences are written by qml/Preferences.qml (QML Settings, category "preferences").
// C++ reads the same QSettings keys here; each fallback must match the default in that file.
inline QVariant value(const char* key, const QVariant& fallback) {
    return QSettings().value(QStringLiteral("preferences/") + QLatin1StringView(key), fallback);
}

// Whether the palette extension `id` is on (ADR 0012); its switch is "<id>Enabled". Only the
// system extensions start on; the list must match the defaults in qml/Preferences.qml.
inline bool extensionOn(const QString& id) {
    static const QStringList system{QStringLiteral("apps"), QStringLiteral("files"),
                                    QStringLiteral("systemSettings"),
                                    QStringLiteral("systemCommands"), QStringLiteral("calculator")};
    return value((id + QStringLiteral("Enabled")).toUtf8().constData(), system.contains(id))
        .toBool();
}
inline bool screenshotEnabled() {
    return extensionOn(QStringLiteral("screenshot"));
}
inline bool recordingEnabled() {
    return extensionOn(QStringLiteral("recording"));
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
inline bool paletteFiles() {
    return value("paletteFiles", true).toBool();
}
// Whether the file search leaves out what people rarely look for: build output, caches, program
// data and system folders (see file_index.cpp).
inline bool filesLeaveOutUsual() {
    return value("filesLeaveOutUsual", true).toBool();
}
// More files and folders the search leaves out, one per line: a name, a path that may start with
// ~/, or a name ending after "*".
inline QString filesLeftOut() {
    return value("filesAlsoLeftOut", QString()).toString();
}
inline bool filesWholeComputer() {
    return value("filesWholeComputer", false).toBool();
}
inline bool paletteBookmarks() {
    return value("paletteBookmarks", false).toBool();
}
// Needs the clipboard extension as well.
inline bool paletteClipboard() {
    return extensionOn(QStringLiteral("clipboard")) && value("paletteClipboard", false).toBool();
}
// Whether the clipboard history is saved, to be there after a restart.
inline bool clipboardKeep() {
    return value("clipboardKeep", false).toBool();
}
// Clips kept, pinned ones aside.
inline int clipboardMost() {
    return value("clipboardMost", 100).toInt();
}
// Days a clip is kept, or 0 for as long as there is room.
inline int clipboardDays() {
    return value("clipboardDays", 30).toInt();
}
// "browser" (the browser's own search engine), "duckduckgo", "google", "bing" or "brave".
inline QString paletteSearch() {
    return value("paletteSearchWith", QStringLiteral("browser")).toString();
}
// Who answers questions: "auto" (the first that is installed), "off", "claude" or "ollama".
inline QString paletteAssistant() {
    return value("paletteAssistant", QStringLiteral("auto")).toString();
}
// The .desktop file of the browser that opens links; empty for the desktop's default.
inline QString paletteBrowser() {
    return value("paletteBrowser", QString()).toString();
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

// The setting that remembers what the user shared, so that the desktop asks only once. `shared` is
// a monitor's name, or "desktop" for all of them.
// shortcut: by the monitor's name; a monitor that moves to another socket is asked for again.
inline QString castTokenKey(const QString& shared) {
    return QStringLiteral("capture/screencastToken-") + shared;
}

// Daylayer's own global shortcuts, with their keys before the user changes them (ADR 0014).
struct BuiltInShortcut {
    QString id;
    QString description;
    QString keys;
};
inline QList<BuiltInShortcut> builtInShortcuts() {
    return {{.id = QStringLiteral("toggle-palette"),
             .description = QStringLiteral("Show or hide the Daylayer palette"),
             .keys = QStringLiteral("Ctrl+Alt+Space")},
            {.id = QStringLiteral("capture-screenshot"),
             .description = QStringLiteral("Take a screenshot"),
             .keys = QStringLiteral("Ctrl+Alt+S")},
            {.id = QStringLiteral("capture-record"),
             .description = QStringLiteral("Start or stop screen recording"),
             .keys = QStringLiteral("Ctrl+Alt+R")},
            {.id = QStringLiteral("emoji"),
             .description = QStringLiteral("Pick an emoji or symbol"),
             .keys = QStringLiteral("Ctrl+Alt+E")},
            {.id = QStringLiteral("clipboard"),
             .description = QStringLiteral("Show the clipboard history"),
             .keys = QStringLiteral("Ctrl+Alt+V")}};
}
// Keys such as "Ctrl+Alt+S", or empty for none.
inline QString shortcutKeys(const BuiltInShortcut& shortcut) {
    return QSettings().value(QStringLiteral("shortcuts/") + shortcut.id, shortcut.keys).toString();
}

} // namespace daylayer::app::preferences
