// SPDX-License-Identifier: GPL-3.0-or-later
// One app or tool on Home: a tile with its icon above its name, or with `small` only a line. One
// whose feature is off says so; a click then opens the page that turns it on.
import QtQuick
import Daylayer

Rectangle {
    id: tile

    property string icon
    property color tint
    property string name
    property string detail
    property bool small: false
    property bool on: true
    signal chosen

    height: small ? 40 : 117
    scale: mouse.pressed ? 0.97 : 1
    radius: small ? Tokens.radiusControl : Tokens.radiusCard
    color: mouse.containsMouse ? Tokens.elevated : small ? Tokens.clear : Tokens.surface
    border.color: activeFocus ? Tokens.focus : small ? "transparent" : Tokens.border
    border.width: activeFocus ? Tokens.focusWidth : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: name
    Accessible.description: tile.on ? detail : qsTr("Off")
    Accessible.onPressAction: chosen()
    Keys.onSpacePressed: chosen()
    Keys.onReturnPressed: chosen()
    Keys.onEnterPressed: chosen()

    Behavior on color {
        Fade {}
    }
    Behavior on scale {
        Glide {}
    }

    IconTile {
        id: picture

        x: tile.small ? 6 : 14
        y: tile.small ? (parent.height - height) / 2 : 14
        size: tile.small ? 24 : 42
        icon: tile.icon
        tint: tile.tint
        opacity: tile.on ? 1 : 0.45
        scale: mouse.containsMouse && !tile.small ? 1.08 : 1

        Behavior on scale {
            Glide {}
        }
    }
    Column {
        x: tile.small ? picture.x + picture.width + Tokens.padSmall : picture.x
        width: parent.width - x - Tokens.padSmall
        anchors.verticalCenter: tile.small ? parent.verticalCenter : undefined
        anchors.bottom: tile.small ? undefined : parent.bottom
        anchors.bottomMargin: 14

        Text {
            width: parent.width
            text: tile.name
            elide: Text.ElideRight
            color: Tokens.text
            font.pointSize: tile.small ? Tokens.textBody : Tokens.textBody * 1.05
            font.weight: tile.small ? Font.Medium : Font.DemiBold
        }
        Text {
            visible: !tile.small
            width: parent.width
            text: tile.on ? tile.detail : qsTr("Off. Click to turn it on")
            elide: Text.ElideRight
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }
    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: tile.chosen()
    }
}
