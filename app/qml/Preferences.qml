// SPDX-License-Identifier: GPL-3.0-or-later
// User preferences, saved by QSettings in ~/.config/daylayer/daylayer.conf under [preferences].
// C++ reads them through app/preferences.h, whose fallbacks must match the defaults here.
pragma Singleton

import QtCore

Settings {
    category: "preferences"

    // Appearance.
    property string theme: "system" // system, light or dark
    property string accent: "blue"

    // Command palette.
    property int paletteRows: 8
    property bool paletteClearQuery: true

    // Screenshot.
    property bool screenshotEnabled: true
    property bool screenshotCopy: true
    property bool screenshotSave: true
    property string screenshotFolder: "" // Empty: Pictures/Screenshots.
    property string screenshotTool: "pen"

    // Screen recording.
    property bool recordingEnabled: true
    property string recordingFolder: "" // Empty: Videos/Screencasts.
    property string recordingEncoder: "auto" // auto or software
    property int recordingQuality: 23
    // Where the recording toolbar starts: topLeft, top, topRight, bottomLeft, bottom or bottomRight.
    property string recordingBarPosition: "top"
}
