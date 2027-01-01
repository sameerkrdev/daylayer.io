// SPDX-License-Identifier: GPL-3.0-or-later
// One entry of the settings navigation.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: navItem

    property string icon
    property color tint: "#8E8E93"
    property string label
    property string pill // A word at the right, such as "New".
    property bool dimmed: false
    property bool current: false
    signal selected
    signal menuWanted(point at) // A right click.
    signal entered // Chosen with Enter: the keyboard goes on to the page.

    width: parent ? parent.width : 0
    height: 32
    radius: Tokens.radiusControl
    color: current ? Tokens.selected : (navMouse.containsMouse ? Tokens.elevated : Tokens.clear)
    border.color: activeFocus ? Tokens.focus : "transparent"
    border.width: activeFocus ? Tokens.focusWidth : 0
    activeFocusOnTab: true
    Accessible.role: Accessible.PageTab
    Accessible.name: label
    Accessible.selected: current
    Accessible.onPressAction: selected()
    Keys.onSpacePressed: selected()
    Keys.onReturnPressed: entered()
    Keys.onEnterPressed: entered()
    onEntered: selected()

    Behavior on color {
        Fade {}
    }

    IconTile {
        x: 6
        anchors.verticalCenter: parent.verticalCenter
        icon: navItem.icon
        tint: navItem.tint
        opacity: navItem.dimmed ? 0.45 : 1
    }
    Text {
        x: 6 + 22 + Tokens.padSmall
        width: parent.width - x - Tokens.padSmall - (mark.visible ? mark.width + Tokens.padSmall : 0)
        elide: Text.ElideRight
        anchors.verticalCenter: parent.verticalCenter
        text: navItem.label
        color: Tokens.text
        font.pointSize: Tokens.textBody
        font.weight: Font.Medium
    }
    Rectangle {
        id: mark

        visible: navItem.pill !== ""
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padSmall
        anchors.verticalCenter: parent.verticalCenter
        width: markText.implicitWidth + 2 * Tokens.padSmall
        height: 20
        radius: height / 2
        color: Tokens.fill

        Text {
            id: markText

            anchors.centerIn: parent
            text: navItem.pill
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }
    MouseArea {
        id: navMouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: mouse => mouse.button === Qt.RightButton ? navItem.menuWanted(Qt.point(mouse.x, mouse.y)) : navItem.selected()
    }
}
