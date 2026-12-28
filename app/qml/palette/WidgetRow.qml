// SPDX-License-Identifier: GPL-3.0-or-later
// The row of small cards above the empty palette. The palette keeps the keyboard: it hands keys
// on to handleKey() while a card is chosen (`current` is 0 or more) and runs the card's actions.
// Dragging a card, or the gap between two, asks for the same actions by their keys.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: root

    property var cards: [] // PaletteModel.widgets
    property int current: -1
    readonly property var chosen: cards[current] ?? null
    property int spacing: Tokens.padSmall
    property string held // The id of the chosen card, to stay with it when it moves.
    property string dragged // The id of the one that the mouse moves.
    readonly property real units: cards.reduce((sum, card) => sum + card.size, 0)
    signal activated // Click or Space: what Enter does.
    signal menuWanted
    signal keysWanted(string keys) // For the chosen card.

    function widthOf(index: int): real {
        return (width - (cards.length - 1) * spacing) * (cards[index]?.size ?? 1) / Math.max(1, units);
    }
    function placeOf(index: int): real {
        let x = 0;
        for (let i = 0; i < index; ++i)
            x += widthOf(i) + spacing;
        return x;
    }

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

    onCurrentChanged: held = cards[current]?.id ?? ""
    onCardsChanged: {
        const at = held === "" ? -1 : cards.findIndex(card => card.id === held);
        current = at >= 0 ? at : Math.min(current, cards.length - 1);
        held = cards[current]?.id ?? "";
    }

    implicitHeight: 72
    height: implicitHeight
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
            readonly property bool media: info.id === "media"
            readonly property bool weather: info.id === "weather"
            // The large part first: a temperature, or the time in another city.
            readonly property bool large: (weather || info.id === "clock") && (info.title ?? "").length < 9

            x: root.placeOf(index)
            width: root.widthOf(index)
            height: root.height
            radius: Tokens.radiusCard
            color: chosen ? Tokens.selected : Tokens.elevated
            opacity: root.dragged !== "" && root.dragged === info.id ? 0.7 : 1
            Accessible.role: Accessible.ListItem
            Accessible.name: qsTr("%1, %2").arg(card.info.title ?? "").arg(card.info.subtitle ?? "")
            Accessible.selected: chosen
            Accessible.onPressAction: {
                root.current = card.index;
                root.activated();
            }

            // For music it is the button that plays and pauses.
            Rectangle {
                id: badge

                x: card.weather ? card.width - width - Tokens.padSmall : Tokens.padMedium
                anchors.verticalCenter: parent.verticalCenter
                width: card.media ? 36 : 22
                height: width
                radius: width / 2
                color: card.media ? Tokens.fill : "transparent"

                PaletteIcon {
                    anchors.centerIn: parent
                    width: card.media ? 18 : 22
                    height: width
                    source: card.info.icon ?? ""
                    iconColor: card.chosen || card.media ? Tokens.text : Tokens.muted
                }
            }
            Column {
                anchors.left: card.weather ? parent.left : badge.right
                anchors.leftMargin: Tokens.padMedium
                anchors.right: card.weather ? badge.left : cover.visible ? cover.left : parent.right
                anchors.rightMargin: card.weather ? Tokens.space : Tokens.padMedium
                anchors.verticalCenter: parent.verticalCenter

                Line {
                    visible: card.media // The artist, over the title.
                    text: card.info.subtitle ?? ""
                }
                Line {
                    text: card.info.title ?? ""
                    color: Tokens.text
                    font.pointSize: card.large ? Tokens.textTitle : Tokens.textBody
                    font.weight: Font.DemiBold
                }
                Line {
                    visible: !card.media
                    text: card.info.subtitle ?? ""
                }
            }
            Image {
                id: cover

                visible: status === Image.Ready && card.width > 150
                anchors.right: parent.right
                anchors.rightMargin: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                width: card.height - 2 * Tokens.padSmall
                height: width
                sourceSize: Qt.size(128, 128)
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                source: card.info.picture ?? ""
            }
            MouseArea {
                property real from: 0
                property bool moving: false

                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                cursorShape: moving ? Qt.ClosedHandCursor : Qt.PointingHandCursor
                onPressed: mouse => {
                    from = mouse.x;
                    moving = false;
                }
                onPositionChanged: mouse => {
                    if (!pressed) {
                        root.current = card.index;
                        return;
                    }
                    if (!moving && Math.abs(mouse.x - from) < 12)
                        return;
                    if (!moving) {
                        moving = true;
                        root.current = card.index;
                        root.dragged = card.info.id;
                    }
                    // The card may have another number since it began to move.
                    const at = root.cards.findIndex(one => one.id === root.dragged);
                    const x = mapToItem(root, mouse.x, 0).x;
                    const middle = index => root.placeOf(index) + root.widthOf(index) / 2;
                    if (at > 0 && x < middle(at - 1))
                        root.keysWanted("Ctrl+Alt+Left");
                    else if (at >= 0 && at < root.cards.length - 1 && x > middle(at + 1))
                        root.keysWanted("Ctrl+Alt+Right");
                }
                onReleased: root.dragged = ""
                onCanceled: root.dragged = ""
                onClicked: mouse => {
                    if (moving)
                        return;
                    root.current = card.index;
                    if (mouse.button === Qt.RightButton)
                        root.menuWanted();
                    else
                        root.activated();
                }
            }
        }
    }

    component Line: Text {
        width: parent?.width ?? 0
        textFormat: Text.PlainText
        elide: Text.ElideRight
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }
    // The gaps, to make the card at their left wider or narrower.
    Repeater {
        model: Math.max(0, root.cards.length - 1)

        MouseArea {
            id: gap

            required property int index

            x: root.placeOf(index + 1) - root.spacing - 3
            width: root.spacing + 6
            height: root.height
            cursorShape: Qt.SplitHCursor
            onPressed: root.current = index
            onPositionChanged: mouse => {
                // One size for each step of a third of what a size is wide.
                const moved = mouse.x - width / 2;
                const step = root.width / Math.max(1, root.units) / 3;
                const left = root.cards[index].size;
                const right = root.cards[index + 1].size;
                if (Math.abs(moved) < step)
                    return;
                const wider = moved > 0;
                // At its end the other card changes instead.
                const own = wider ? left < 3 : left > 1;
                if (!own && !(wider ? right > 1 : right < 3))
                    return;
                root.current = own ? index : index + 1;
                root.keysWanted(wider === own ? "Ctrl+=" : "Ctrl+-");
            }

            Rectangle {
                visible: gap.pressed
                anchors.centerIn: parent
                width: 2
                height: parent.height / 2
                radius: 1
                color: Tokens.focus
            }
        }
    }
}
