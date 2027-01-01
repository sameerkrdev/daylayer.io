// SPDX-License-Identifier: GPL-3.0-or-later
// The bar at the top of an app's window: Home, what its first children do, a line about what is
// open, and at the right `trailing`.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: bar

    default property alias leading: left.data
    property alias trailing: right.data
    property string note
    property bool alert: false // The note is a message, to be read aloud.

    width: parent?.width ?? 0
    height: 52
    color: Tokens.surface

    Row {
        id: left

        x: Tokens.padMedium
        anchors.verticalCenter: parent.verticalCenter
        spacing: Tokens.padSmall

        IconButton {
            icon: "grid"
            label: qsTr("Home: all of Daylayer's apps and tools")
            checked: true
            iconColor: Tokens.text
            Accessible.checkable: false
            onActivated: UseIn.send("home", "home")
        }
    }
    Text {
        x: left.x + left.width + Tokens.padSmall
        width: Math.max(0, right.x - x - Tokens.padMedium)
        anchors.verticalCenter: parent.verticalCenter
        text: bar.note
        textFormat: Text.PlainText
        elide: Text.ElideMiddle
        color: Tokens.muted
        font.pointSize: Tokens.textBody
        Accessible.role: bar.alert ? Accessible.AlertMessage : Accessible.StaticText
        Accessible.name: text
    }
    Row {
        id: right

        anchors.right: parent.right
        anchors.rightMargin: Tokens.padMedium
        anchors.verticalCenter: parent.verticalCenter
        spacing: Tokens.padSmall
    }
    Divider {
        anchors.bottom: parent.bottom
    }
}
