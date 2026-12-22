// SPDX-License-Identifier: GPL-3.0-or-later
// Says that an optional program is not installed, what it is for, and the command that installs
// it, to copy. Daylayer never installs anything itself. Hidden while the program is there; it looks
// again when the window gets the keyboard back, such as after a visit to the terminal.
import QtQuick
import Daylayer

Card {
    id: card

    required property string program
    property string purpose
    property bool missing: !LocalTools.has(program)
    readonly property bool active: Window.active
    readonly property string command: LocalTools.installCommand(program)

    visible: missing
    onActiveChanged: missing = !LocalTools.has(program)

    SettingRow {
        icon: "info"
        title: qsTr("%1 is not installed").arg(card.program)
        description: card.purpose + " " + (card.command !== "" ? qsTr("Install it in a terminal with: %1").arg(card.command) : qsTr("Install it with your package manager."))

        TextButton {
            icon: "clipboard"
            text: card.command !== "" ? qsTr("Copy the command") : qsTr("Copy the name")
            onClicked: LocalTools.copy(card.command !== "" ? card.command : card.program)
        }
    }
}
