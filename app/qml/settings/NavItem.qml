// SPDX-License-Identifier: GPL-3.0-or-later
// One entry of the settings navigation.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: navItem

    property string icon
    property string label
    property bool dimmed: false
    property bool current: false
    signal selected

    width: parent ? parent.width : 0
    height: 36
    radius: Tokens.radiusControl
    color: current ? Tokens.elevated : (navMouse.containsMouse ? Tokens.canvas : "transparent")
    border.color: activeFocus ? Tokens.focus : "transparent"
    border.width: activeFocus ? Tokens.focusWidth : 0
    activeFocusOnTab: true
    Accessible.role: Accessible.PageTab
    Accessible.name: label
    Accessible.selected: current
    Accessible.onPressAction: selected()
    Keys.onSpacePressed: selected()
    Keys.onReturnPressed: selected()

    Rectangle {
        visible: navItem.current
        x: 0
        anchors.verticalCenter: parent.verticalCenter
        width: 3
        height: 16
        radius: 2
        color: Tokens.focus
    }
    Icon {
        x: Tokens.padMedium
        anchors.verticalCenter: parent.verticalCenter
        name: navItem.icon
        color: navItem.current ? Tokens.focus : Tokens.text
        opacity: navItem.dimmed ? 0.5 : 1
    }
    Text {
        x: Tokens.padMedium + 30
        anchors.verticalCenter: parent.verticalCenter
        text: navItem.label
        color: Tokens.text
        opacity: navItem.dimmed ? 0.5 : 1
        font.pointSize: Tokens.textBody
    }
    MouseArea {
        id: navMouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: navItem.selected()
    }
}
