// SPDX-License-Identifier: GPL-3.0-or-later
// A tool with its name under its icon, for the column at the left of an editor.
import QtQuick
import Daylayer

Rectangle {
    id: tab

    property string icon
    property string text
    property string label: text // Accessible name and, where it says more, the tooltip.
    property bool current: false
    signal chosen

    width: parent?.width ?? 0
    height: 44
    radius: Tokens.radiusControl
    color: current ? Tokens.selected : (mouse.containsMouse ? Tokens.elevated : Tokens.clear)
    border.color: activeFocus ? Tokens.focus : "transparent"
    border.width: activeFocus ? Tokens.focusWidth : 0
    activeFocusOnTab: true
    Accessible.role: Accessible.PageTab
    Accessible.name: label
    Accessible.selected: current
    Accessible.onPressAction: chosen()
    Keys.onSpacePressed: chosen()
    Keys.onReturnPressed: chosen()
    Keys.onEnterPressed: chosen()

    Behavior on color {
        Fade {}
    }

    Column {
        anchors.centerIn: parent
        width: parent.width
        spacing: 1

        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 18
            height: 18
            name: tab.icon
            color: tab.current ? Tokens.focus : Tokens.text
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: tab.text
            color: tab.current ? Tokens.focus : Tokens.text
            font.pointSize: 8.5
        }
    }
    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: tab.chosen()
    }
}
