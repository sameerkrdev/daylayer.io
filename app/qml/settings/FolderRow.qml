// SPDX-License-Identifier: GPL-3.0-or-later
// A chosen folder, or the default when none is chosen, with Use default and Choose buttons.
// `key` is the Preferences key that holds the folder.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: folderRow

    required property SettingsBackend backend
    property string key
    property string path
    property string fallback

    width: parent ? parent.width : 0
    height: 34

    Rectangle {
        x: 34
        width: parent.width - x - folderButtons.width - Tokens.padSmall
        height: parent.height
        radius: Tokens.radiusControl
        color: Tokens.canvas
        border.color: Tokens.border

        Text {
            anchors.fill: parent
            anchors.leftMargin: Tokens.padSmall
            anchors.rightMargin: Tokens.padSmall
            verticalAlignment: Text.AlignVCenter
            text: folderRow.path.length > 0 ? folderRow.path : folderRow.fallback
            color: folderRow.path.length > 0 ? Tokens.text : Tokens.muted
            elide: Text.ElideMiddle
            font.pointSize: Tokens.textHint
            Accessible.role: Accessible.StaticText
            Accessible.name: qsTr("Folder: %1").arg(text)
        }
    }
    Row {
        id: folderButtons

        anchors.right: parent.right
        spacing: Tokens.padSmall

        TextButton {
            visible: folderRow.path.length > 0
            text: qsTr("Use default")
            onClicked: Preferences[folderRow.key] = ""
        }
        TextButton {
            icon: "folder"
            text: qsTr("Choose…")
            onClicked: folderRow.backend.chooseFolder(folderRow.key)
        }
    }
}
