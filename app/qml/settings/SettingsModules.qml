// SPDX-License-Identifier: GPL-3.0-or-later
// The modules the settings window lists. A new module adds an entry here and a page file, then
// a Component for that page in SettingsWindow.qml.
//   page: page id; icon: Icon name; shortcut: GlobalShortcuts id, or "" for none;
//   setting: the Preferences switch that turns the module on, or "" when it is always on.
pragma Singleton

import QtQuick

QtObject {
    readonly property var all: [
        {
            page: "palette",
            icon: "search",
            name: qsTr("Command palette"),
            description: qsTr("Find apps, files and commands, and get answers, from the keyboard."),
            shortcut: "toggle-palette",
            setting: ""
        },
        {
            page: "screenshot",
            icon: "camera",
            name: qsTr("Screenshot"),
            description: qsTr("Select an area, mark it up, then copy or save it."),
            shortcut: "capture-screenshot",
            setting: "screenshotEnabled"
        },
        {
            page: "recording",
            icon: "film",
            name: qsTr("Screen recording"),
            description: qsTr("Record an area, a screen or a window, with the webcam and sound, pause and drawing."),
            shortcut: "capture-record",
            setting: "recordingEnabled"
        }
    ]

    function find(page: string): var {
        return all.find(m => m.page === page) || null;
    }
}
