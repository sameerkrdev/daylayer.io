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
    property bool dimmed: false
    property bool current: false
    signal selected
    signal entered // Chosen with Enter: the keyboard goes on to the page.

    width: parent ? parent.width : 0
    height: 32
    radius: Tokens.radiusControl
    color: current ? Tokens.selected : (navMouse.containsMouse ? Tokens.elevated : "transparent")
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

    IconTile {
        x: 6
        anchors.verticalCenter: parent.verticalCenter
        icon: navItem.icon
        tint: navItem.tint
        opacity: navItem.dimmed ? 0.45 : 1
    }
    Text {
        x: 6 + 22 + Tokens.padSmall
        width: parent.width - x - Tokens.padSmall
        elide: Text.ElideRight
        anchors.verticalCenter: parent.verticalCenter
        text: navItem.label
        color: Tokens.text
        font.pointSize: Tokens.textBody
        font.weight: Font.Medium
    }
    MouseArea {
        id: navMouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: navItem.selected()
    }
}
