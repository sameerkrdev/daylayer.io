// SPDX-License-Identifier: GPL-3.0-or-later
// A drawing of a page of pictures with 3 to 6 columns, to choose between them.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: tile

    property int columns
    property bool checked: false
    signal chosen

    spacing: Tokens.space

    Rectangle {
        width: 112
        height: 66
        radius: Tokens.radiusControl
        color: tile.checked ? Tokens.accentFill : Tokens.fill
        border.color: activeFocus ? Tokens.text : "transparent"
        border.width: Tokens.focusWidth
        activeFocusOnTab: true
        Accessible.role: Accessible.RadioButton
        Accessible.name: qsTr("%1 columns").arg(tile.columns)
        Accessible.checked: tile.checked
        Accessible.onPressAction: tile.chosen()
        Keys.onSpacePressed: tile.chosen()
        Keys.onReturnPressed: tile.chosen()

        Grid {
            anchors.centerIn: parent
            columns: tile.columns
            spacing: 3

            Repeater {
                model: 2 * tile.columns

                Rectangle {
                    width: (84 - 3 * (tile.columns - 1)) / tile.columns
                    height: 18
                    radius: 2
                    color: Tokens.surface
                }
            }
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: tile.chosen()
        }
    }
    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        text: tile.columns
        color: tile.checked ? Tokens.text : Tokens.muted
        font.pointSize: Tokens.textHint
        font.weight: tile.checked ? Font.DemiBold : Font.Normal
    }
}
