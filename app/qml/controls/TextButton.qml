// SPDX-License-Identifier: GPL-3.0-or-later
// A button with text and an optional icon, for forms such as the settings window. A `primary`
// one, the main action of its place, is filled with the accent; a `quiet` one shows its box only
// under the mouse. `opens` draws the chevron of a button that opens a list.
import QtQuick
import Daylayer

Rectangle {
    id: button

    property string text
    property string icon
    property string label: text // Accessible name.
    property bool primary: false
    property bool quiet: false
    property bool opens: false
    signal clicked

    implicitWidth: buttonRow.implicitWidth + 2 * Tokens.padMedium
    height: 30
    radius: Tokens.radiusControl
    opacity: enabled ? (buttonMouse.pressed ? 0.8 : 1) : 0.45
    color: primary ? Tokens.accentFill : (buttonMouse.containsMouse ? Tokens.elevated : (quiet ? "transparent" : Tokens.surface))
    border.color: activeFocus ? Tokens.focus : (primary || quiet ? "transparent" : Tokens.border)
    border.width: activeFocus ? Tokens.focusWidth : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: clicked()
    Keys.onSpacePressed: clicked()
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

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
            color: button.primary ? Tokens.onAccent : Tokens.text
        }
        Text {
            visible: button.text !== ""
            anchors.verticalCenter: parent.verticalCenter
            text: button.text
            textFormat: Text.PlainText
            color: button.primary ? Tokens.onAccent : Tokens.text
            font.pointSize: Tokens.textHint
            font.weight: Font.Medium
        }
        Icon {
            visible: button.opens
            anchors.verticalCenter: parent.verticalCenter
            width: 12
            height: 12
            rotation: 90
            name: "chevron"
            color: Tokens.muted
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
