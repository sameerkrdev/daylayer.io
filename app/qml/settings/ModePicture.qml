// SPDX-License-Identifier: GPL-3.0-or-later
// A drawing of the palette in its compact or full form, to choose between them.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: mode

    property bool compact: false
    property bool checked: false
    property string name
    signal chosen

    spacing: Tokens.space

    Rectangle {
        width: 112
        height: 66
        radius: Tokens.radiusControl
        color: mode.checked ? Tokens.accentFill : Tokens.fill
        border.color: activeFocus ? Tokens.text : "transparent"
        border.width: Tokens.focusWidth
        activeFocusOnTab: true
        Accessible.role: Accessible.RadioButton
        Accessible.name: mode.name
        Accessible.checked: mode.checked
        Accessible.onPressAction: mode.chosen()
        Keys.onSpacePressed: mode.chosen()
        Keys.onReturnPressed: mode.chosen()

        Rectangle {
            anchors.centerIn: parent
            width: 74
            height: mode.compact ? 11 : 44
            radius: mode.compact ? height / 2 : 6
            color: Tokens.surface

            Rectangle {
                x: 5
                y: 4
                width: 22
                height: 3
                radius: 1.5
                color: Tokens.muted
            }
            Rectangle {
                visible: !mode.compact
                x: 3
                y: 12
                width: parent.width - 6
                height: 7
                radius: 2
                color: Tokens.selected
            }
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: mode.chosen()
        }
    }
    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        text: mode.name
        color: mode.checked ? Tokens.text : Tokens.muted
        font.pointSize: Tokens.textHint
        font.weight: mode.checked ? Font.DemiBold : Font.Normal
    }
}
