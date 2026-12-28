// SPDX-License-Identifier: GPL-3.0-or-later
// On the pages of what needs the AI's tools, while those are off.
import QtQuick
import Daylayer

Notice {
    id: notice

    required property AiToolsBackend tools

    visible: !tools.on
    text: qsTr("This needs the tools for the AI, which are off. Turning them on lets a chat read with those you choose; each change is shown to you first.")

    TextButton {
        primary: true
        text: qsTr("Turn them on")
        onClicked: notice.tools.on = true
    }
}
