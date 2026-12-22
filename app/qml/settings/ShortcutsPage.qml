// SPDX-License-Identifier: GPL-3.0-or-later
// A key combination, a short name (alias) and a switch for every command of the palette.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    property var commands: []

    function refresh() {
        commands = backend.palette.commands(filter.text);
    }

    spacing: Tokens.padMedium
    Component.onCompleted: refresh()

    Text {
        width: parent.width
        text: page.backend.ownsShortcuts ? qsTr("Give any command, app or script a key combination, or a short name to type in the palette. Keys work everywhere. A red box means something else already uses those keys.") : qsTr("Give any command, app or script a key combination, or a short name to type in the palette. Keys work while the palette is open; GNOME asks once before they also work everywhere.")
        color: Tokens.muted
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textBody
    }
    TextArea {
        id: filter

        width: parent.width
        singleLine: true
        label: qsTr("Search commands, apps and scripts")
        onEdited: page.refresh()
    }
    CommandTable {
        width: parent.width
        backend: page.backend
        commands: page.commands
        onChanged: page.refresh()
    }
}
