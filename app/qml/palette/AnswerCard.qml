// SPDX-License-Identifier: GPL-3.0-or-later
// The palette's first answer, as Raycast's calculator: the question at the left, the answer at the
// right, each with a word below, and an arrow on the line between them (CMD-189).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: card

    property string asked
    property string answer
    property string about // How to read the answer.

    // "10 km" of "10 km in miles".
    readonly property bool says: about !== "" && asked.toLowerCase().startsWith(about.toLowerCase())

    Half {
        text: card.says ? card.about : card.asked
        name: qsTr("Question")
    }
    Half {
        x: parent.width / 2
        text: card.answer
        name: card.about !== "" && !card.says ? card.about : qsTr("Answer")
    }
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        width: 1
        height: parent.height
        color: Tokens.border
        opacity: 0.6
    }
    Rectangle {
        anchors.centerIn: parent
        width: 24
        height: 24
        radius: 12
        color: Tokens.surface

        Icon {
            anchors.centerIn: parent
            width: 14
            height: 14
            rotation: 90
            name: "forward"
            color: Tokens.muted
        }
    }

    component Half: Column {
        id: half

        property string text
        property string name

        width: card.width / 2
        anchors.verticalCenter: parent?.verticalCenter
        spacing: Tokens.padSmall

        Text {
            width: parent.width
            height: 40
            leftPadding: Tokens.padLarge
            rightPadding: Tokens.padLarge
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: half.text
            textFormat: Text.PlainText
            elide: Text.ElideRight
            maximumLineCount: 1
            fontSizeMode: Text.HorizontalFit
            minimumPointSize: Tokens.textBody
            color: Tokens.text
            font.pointSize: Tokens.textBody * 1.8
            font.weight: Font.Bold
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(nameText.implicitWidth, card.width / 2 - 3 * Tokens.padLarge) + 2 * Tokens.padSmall
            height: 22
            radius: 6
            color: Tokens.fill

            Text {
                id: nameText

                anchors.centerIn: parent
                width: parent.width - 2 * Tokens.padSmall
                horizontalAlignment: Text.AlignHCenter
                text: half.name
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
        }
    }
}
