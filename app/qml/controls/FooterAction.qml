// SPDX-License-Identifier: GPL-3.0-or-later
// One action with its keys, in a Pill.
import QtQuick
import Daylayer

Rectangle {
    id: action

    property string text
    property string keys
    property bool danger: false
    property bool quiet: false // Not the main one.
    signal activated

    anchors.verticalCenter: parent ? parent.verticalCenter : undefined
    width: actionRow.implicitWidth + 2 * Tokens.padSmall
    height: 26
    radius: height / 2
    color: actionMouse.containsMouse ? Tokens.elevated : "transparent"
    Accessible.role: Accessible.Button
    Accessible.name: text + ", " + keys
    Accessible.onPressAction: activated()

    Row {
        id: actionRow

        anchors.centerIn: parent
        spacing: Tokens.padSmall

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: action.text
            textFormat: Text.PlainText
            color: action.danger ? Tokens.error : (action.quiet ? Tokens.muted : Tokens.text)
            font.pointSize: Tokens.textHint
            font.weight: Font.Medium
        }
        KeyCombo {
            anchors.verticalCenter: parent.verticalCenter
            trigger: action.keys
            capHeight: 18
        }
    }
    MouseArea {
        id: actionMouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: action.activated()
    }
}
