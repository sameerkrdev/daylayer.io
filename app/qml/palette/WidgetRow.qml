// SPDX-License-Identifier: GPL-3.0-or-later
// The row of small cards above the empty palette. The palette keeps the keyboard: it hands keys
// on to handleKey() while a card is chosen (`current` is 0 or more) and runs the card's actions.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Row {
    id: root

    property var cards: [] // PaletteModel.widgets
    property int current: -1
    readonly property var chosen: cards[current] ?? null
    signal activated // Click or Space: what Enter does.
    signal menuWanted

    // True when it took the key. Down and Escape go back to the results.
    function handleKey(event) {
        switch (event.key) {
        case Qt.Key_Left:
            current = Math.max(0, current - 1);
            return true;
        case Qt.Key_Right:
            current = Math.min(cards.length - 1, current + 1);
            return true;
        case Qt.Key_Down:
        case Qt.Key_Escape:
            current = -1;
            return true;
        case Qt.Key_Space:
            if (chosen?.id !== "media")
                return false;
            activated();
            return true;
        }
        return false;
    }

    onCardsChanged: current = Math.min(current, cards.length - 1)

    spacing: Tokens.padSmall
    Accessible.role: Accessible.List
    Accessible.name: qsTr("Cards")

    Repeater {
        // By number, so that a card stays when only its text changes.
        model: root.cards.length

        Rectangle {
            id: card

            required property int index
            readonly property var info: root.cards[index] ?? ({})
            readonly property bool chosen: root.current === index

            width: (root.width - (root.cards.length - 1) * root.spacing) / root.cards.length
            height: 64
            radius: Tokens.radiusCard
            color: chosen ? Tokens.selected : Tokens.elevated
            Accessible.role: Accessible.ListItem
            Accessible.name: qsTr("%1, %2").arg(card.info.title ?? "").arg(card.info.subtitle ?? "")
            Accessible.selected: chosen
            Accessible.onPressAction: {
                root.current = card.index;
                root.activated();
            }

            PaletteIcon {
                id: cardIcon

                x: Tokens.padMedium
                anchors.verticalCenter: parent.verticalCenter
                width: 22
                height: 22
                source: card.info.icon ?? ""
                iconColor: card.chosen ? Tokens.text : Tokens.muted
            }
            Column {
                anchors.left: cardIcon.right
                anchors.leftMargin: Tokens.padMedium
                anchors.right: parent.right
                anchors.rightMargin: Tokens.padMedium
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                Text {
                    width: parent.width
                    text: card.info.title ?? ""
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: Font.DemiBold
                }
                Text {
                    width: parent.width
                    text: card.info.subtitle ?? ""
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                cursorShape: Qt.PointingHandCursor
                onPositionChanged: root.current = card.index
                onClicked: mouse => {
                    root.current = card.index;
                    if (mouse.button === Qt.RightButton)
                        root.menuWanted();
                    else
                        root.activated();
                }
            }
        }
    }
}
