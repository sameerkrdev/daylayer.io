// SPDX-License-Identifier: GPL-3.0-or-later
// The messages of one AI chat, for the chat window and the palette. It stays at the end while an
// answer arrives, unless the user scrolls up.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: view

    required property var backend // An AiBackend.
    property string chatId
    property bool compact: false
    property var turns: []
    property string arriving
    property bool busy: false
    property bool following: true
    signal editWanted(int index, string text)

    function reload() {
        const next = backend && chatId !== "" ? backend.turns(chatId) : [];
        // The same messages keep their place and selection.
        if (JSON.stringify(next) !== JSON.stringify(turns))
            turns = next;
        busy = backend && chatId !== "" ? backend.chat(chatId).busy : false;
        arriving = backend && chatId !== "" ? backend.arriving(chatId) : "";
    }

    function scroll(pages) {
        const least = list.originY;
        const most = Math.max(least, least + list.contentHeight - list.height);
        list.contentY = Math.max(least, Math.min(most, list.contentY + pages * list.height));
        following = list.contentY >= most - 1;
    }

    // The last whole answer.
    function lastAnswer() {
        const answers = turns.filter(turn => turn.role !== "user" && turn.text !== "");
        return busy || answers.length === 0 ? "" : answers[answers.length - 1].text;
    }

    onChatIdChanged: {
        following = true;
        reload();
    }
    onTurnsChanged: following = true
    onBackendChanged: reload()
    Component.onCompleted: reload()

    Connections {
        function onChanged() {
            view.reload();
        }
        function onGrew(id) {
            if (id === view.chatId)
                view.arriving = view.backend.arriving(id);
        }

        target: view.backend
    }

    ListView {
        id: list

        anchors.fill: parent
        model: view.turns.length
        clip: true
        spacing: view.compact ? Tokens.padLarge : Tokens.space // Its buttons keep messages apart.
        topMargin: Tokens.padMedium
        bottomMargin: Tokens.padMedium
        cacheBuffer: 4000 // Heights that are known make for even scrolling.
        boundsBehavior: Flickable.StopAtBounds
        onContentHeightChanged: if (view.following)
            Qt.callLater(list.positionViewAtEnd)
        onHeightChanged: if (view.following)
            Qt.callLater(list.positionViewAtEnd)
        onMovementEnded: view.following = atYEnd
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Messages")

        delegate: ChatMessage {
            required property int index
            readonly property var turn: view.turns[index] ?? ({})

            width: ListView.view.width
            backend: view.backend
            role: turn.role ?? ""
            text: turn.text ?? ""
            model: turn.model ?? ""
            problem: turn.problem ?? ""
            last: index === view.turns.length - 1 && !view.busy
            compact: view.compact
            onEditWanted: view.editWanted(index, text)
            onRegenerateWanted: view.backend.regenerate(view.chatId)
            onLinkHovered: link => address.text = link
        }
        footer: Item {
            width: ListView.view.width
            height: view.busy ? live.height + list.spacing : 0

            ChatMessage {
                id: live

                visible: view.busy
                y: list.spacing
                width: parent.width
                backend: view.backend
                text: view.arriving
                busy: true
                compact: view.compact
                onLinkHovered: link => address.text = link
            }
        }
    }

    // Where the link under the mouse goes, before it is clicked.
    Rectangle {
        visible: address.text !== ""
        anchors.bottom: parent.bottom
        width: Math.min(address.implicitWidth, parent.width - 2 * Tokens.padSmall) + 2 * Tokens.padSmall
        height: address.implicitHeight + Tokens.padSmall
        radius: Tokens.radiusControl
        color: Tokens.surface
        border.color: Tokens.border

        Text {
            id: address

            anchors.verticalCenter: parent.verticalCenter
            x: Tokens.padSmall
            width: parent.width - 2 * x
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }
}
