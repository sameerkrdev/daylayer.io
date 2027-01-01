// SPDX-License-Identifier: GPL-3.0-or-later
// A dialog over its window: the window goes dim, and a card in the middle has the title and what is
// put in it, which scrolls when it is long. A click beside it, Escape and its button close it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

MouseArea {
    id: sheet

    default property alias content: inside.data
    property string title
    property string icon
    property color tint: "#8E8E93"
    property int cardWidth: 640
    signal closed
    signal submitted // Ctrl+Enter, for one that is a form.

    parent: Window.contentItem ?? null
    anchors.fill: parent
    z: 900
    hoverEnabled: true // Nothing behind it reacts to the mouse.
    onClicked: closed()
    onWheel: wheel => wheel.accepted = true
    onVisibleChanged: come()
    Component.onCompleted: come()

    function come(): void {
        if (!visible)
            return;
        card.forceActiveFocus();
        dim.restart();
        arrive.restart();
    }

    Shortcut {
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        enabled: sheet.visible
        onActivated: sheet.submitted()
    }

    Rectangle {
        id: behind

        anchors.fill: parent
        color: "#000000"
        opacity: 0.45

        NumberAnimation {
            id: dim

            target: behind
            property: "opacity"
            from: 0
            to: 0.45
            duration: Tokens.quick
        }
    }
    Rectangle {
        id: card

        anchors.centerIn: parent
        width: Math.min(sheet.cardWidth, sheet.width - 4 * Tokens.padLarge)
        height: Math.min(head.height + inside.childrenRect.height + 2 * Tokens.padLarge, sheet.height - 4 * Tokens.padLarge)
        radius: Tokens.radiusTransient
        color: Tokens.canvas
        border.color: Tokens.border
        Accessible.role: Accessible.Dialog
        Accessible.name: sheet.title
        Keys.onShortcutOverride: event => event.accepted = event.key === Qt.Key_Escape
        Keys.onEscapePressed: sheet.closed()

        Shadow {}
        Arrive {
            id: arrive

            target: card
        }
        MouseArea {
            anchors.fill: parent // Clicks here do not close it.
        }
        Item {
            id: head

            width: parent.width
            height: 56

            IconTile {
                id: headTile

                visible: sheet.icon !== ""
                x: Tokens.padLarge
                anchors.verticalCenter: parent.verticalCenter
                icon: sheet.icon
                tint: sheet.tint
            }
            Text {
                x: headTile.visible ? headTile.x + headTile.width + Tokens.padSmall : Tokens.padLarge
                width: closeButton.x - x - Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                text: sheet.title
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textBody * 1.1
                font.weight: Font.DemiBold
            }
            IconButton {
                id: closeButton

                anchors.right: parent.right
                anchors.rightMargin: Tokens.padMedium
                anchors.verticalCenter: parent.verticalCenter
                icon: "close"
                label: qsTr("Close (Esc)")
                onActivated: sheet.closed()
            }
        }
        Flickable {
            x: Tokens.padLarge
            y: head.height
            width: parent.width - 2 * x
            height: parent.height - y - Tokens.padLarge
            contentHeight: inside.childrenRect.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            Item {
                id: inside

                width: parent.width
                height: childrenRect.height
            }
        }
    }
}
