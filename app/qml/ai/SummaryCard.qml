// SPDX-License-Identifier: GPL-3.0-or-later
// What the model gets in place of the older messages of a long chat (AI-089).
import QtQuick
import Daylayer

Rectangle {
    id: card

    property int count: 0 // How many messages it stands for.
    property string summary
    property bool open: false

    implicitHeight: body.height + 2 * Tokens.padSmall
    radius: Tokens.radiusControl
    color: Tokens.canvas
    border.color: Tokens.border
    Accessible.role: Accessible.Grouping
    Accessible.name: title.text
    Accessible.description: summary

    Column {
        id: body

        x: Tokens.padMedium
        y: Tokens.padSmall
        width: parent.width - 2 * x
        spacing: Tokens.space

        Item {
            width: parent.width
            height: Math.max(20, title.height)

            Icon {
                id: mark

                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                name: "layers"
                color: Tokens.muted
            }
            Text {
                id: title

                anchors.left: mark.right
                anchors.leftMargin: Tokens.padSmall
                anchors.right: more.left
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("The first %1 messages reach the model as a summary").arg(card.count)
                wrapMode: Text.Wrap
                color: Tokens.text
                font.pointSize: Tokens.textHint
            }
            IconButton {
                id: more

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                icon: "chevron"
                rotation: card.open ? -90 : 90
                label: card.open ? qsTr("Hide the summary") : qsTr("Show the summary")
                iconColor: Tokens.muted
                onActivated: card.open = !card.open
            }
        }
        Text {
            visible: card.open
            width: parent.width
            text: card.summary
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }
}
