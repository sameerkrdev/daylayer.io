// SPDX-License-Identifier: GPL-3.0-or-later
// A one-line box for a secret: it shows dots.
import QtQuick
import Daylayer

Rectangle {
    id: field

    property alias text: input.text
    property string label // Accessible name, also shown as a hint while the box is empty.
    signal accepted

    implicitWidth: 260
    implicitHeight: 34
    radius: Tokens.radiusControl
    color: Tokens.canvas
    border.color: input.activeFocus ? Tokens.focus : Tokens.border
    border.width: input.activeFocus ? Tokens.focusWidth : 1

    TextInput {
        id: input

        anchors.fill: parent
        anchors.margins: Tokens.padSmall
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        echoMode: TextInput.Password
        inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
        color: Tokens.text
        selectionColor: Tokens.focus
        selectedTextColor: Tokens.surface
        activeFocusOnTab: true
        font.pointSize: Tokens.textBody
        Accessible.role: Accessible.EditableText
        Accessible.passwordEdit: true
        Accessible.name: field.label
        onAccepted: field.accepted()

        Text {
            anchors.fill: parent
            verticalAlignment: Text.AlignVCenter
            visible: input.text === ""
            text: field.label
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Tokens.muted
            font: input.font
            Accessible.ignored: true
        }
    }
}
