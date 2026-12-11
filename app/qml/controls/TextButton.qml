// SPDX-License-Identifier: GPL-3.0-or-later
// A bordered button with text and an optional icon, for forms such as the settings window.
import QtQuick
import Daylayer

Rectangle {
    id: button

    property string text
    property string icon
    property string label: text // Accessible name.
    signal clicked

    width: buttonRow.implicitWidth + 2 * Tokens.padMedium
    height: 34
    radius: Tokens.radiusControl
    opacity: enabled ? 1 : 0.45
    color: buttonMouse.containsMouse ? Tokens.elevated : Tokens.surface
    border.color: activeFocus ? Tokens.focus : Tokens.border
    border.width: activeFocus ? Tokens.focusWidth : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: clicked()
    Keys.onSpacePressed: clicked()

    Row {
        id: buttonRow

        anchors.centerIn: parent
        spacing: 6

        Icon {
            visible: button.icon !== ""
            anchors.verticalCenter: parent.verticalCenter
            width: 16
            height: 16
            name: button.icon
        }
        Text {
            visible: button.text !== ""
            anchors.verticalCenter: parent.verticalCenter
            text: button.text
            color: Tokens.text
            font.pointSize: Tokens.textHint
        }
    }
    MouseArea {
        id: buttonMouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: button.clicked()
    }
}
