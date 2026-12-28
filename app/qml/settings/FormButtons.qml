// SPDX-License-Identifier: GPL-3.0-or-later
// The foot of a form in a Sheet: what is wrong with it, Cancel and Save.
import QtQuick
import Daylayer

Column {
    id: foot

    property string problem
    signal saved
    signal cancelled

    width: parent?.width ?? 0
    spacing: Tokens.padSmall

    Text {
        visible: foot.problem !== ""
        width: parent.width
        text: foot.problem
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Tokens.error
        font.pointSize: Tokens.textHint
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    Row {
        anchors.right: parent.right
        spacing: Tokens.padSmall

        TextButton {
            text: qsTr("Cancel")
            onClicked: foot.cancelled()
        }
        TextButton {
            primary: true
            text: qsTr("Save (Ctrl+Enter)")
            label: qsTr("Save")
            onClicked: foot.saved()
        }
    }
}
