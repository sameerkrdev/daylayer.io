// SPDX-License-Identifier: GPL-3.0-or-later
// A card that says something at the top of a feature's settings, with the buttons for it.
import QtQuick
import Daylayer

Card {
    id: notice

    property string text
    default property alias buttons: noticeButtons.data

    width: parent?.width ?? 0

    Column {
        width: parent.width
        spacing: Tokens.padSmall

        Text {
            width: parent.width
            text: notice.text
            textFormat: Text.PlainText
            color: Tokens.text
            wrapMode: Text.Wrap
            font.pointSize: Tokens.textBody
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
        Row {
            id: noticeButtons

            visible: children.length > 0
            spacing: Tokens.padSmall
        }
    }
}
