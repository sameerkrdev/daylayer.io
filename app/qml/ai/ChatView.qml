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
    property var steps: []
    property bool busy: false
    property bool summarising: false
    property string queued // The message that waits for the answer (AI-087).
    property string summary
    property int summarised: 0 // How many messages it stands for.
    property real zoom: 1
    property int marked: -1 // The message that a search found.
    property bool following: true
    signal editWanted(int index, string text)
    signal branchWanted(int index)

    function reload() {
        const next = backend && chatId !== "" ? backend.turns(chatId) : [];
        // The same messages keep their place and selection.
        if (JSON.stringify(next) !== JSON.stringify(turns))
            turns = next;
        const chat = backend && chatId !== "" ? backend.chat(chatId) : {};
        busy = chat.busy ?? false;
        summarising = chat.summarising ?? false;
        queued = chat.queued ?? "";
        summary = chat.summary ?? "";
        summarised = chat.summarised ?? 0;
        readArriving();
    }

    function readArriving() {
        arriving = backend && chatId !== "" ? backend.arriving(chatId) : "";
        const next = backend && chatId !== "" ? backend.steps(chatId) : [];
        if (JSON.stringify(next) !== JSON.stringify(steps))
            steps = next;
    }

    // Shows a message and marks it.
    function mark(index) {
        marked = index;
        if (index >= 0) {
            following = false;
            list.positionViewAtIndex(index, ListView.Contain);
        }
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
        marked = -1;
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
                view.readArriving();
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

        ScrollThumb {}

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
            steps: turn.steps ?? []
            last: index === view.turns.length - 1 && !view.busy
            compact: view.compact
            attachments: turn.attachments ?? []
            zoom: view.zoom
            marked: index === view.marked
            onBranchWanted: view.branchWanted(index)
            onEditWanted: view.editWanted(index, text)
            onRegenerateWanted: view.backend.regenerate(view.chatId)
            onLinkHovered: link => address.text = link
        }
        header: SummaryCard {
            width: ListView.view.width
            height: visible ? implicitHeight + list.spacing : 0
            visible: view.summary !== ""
            count: view.summarised
            summary: view.summary
        }
        footer: Item {
            width: ListView.view.width
            height: (view.busy ? live.height + list.spacing : 0) + (waiting.visible ? waiting.height + list.spacing : 0)

            ChatMessage {
                id: live

                visible: view.busy
                y: list.spacing
                width: parent.width
                backend: view.backend
                text: view.arriving
                steps: view.steps
                busy: true
                compact: view.compact
                zoom: view.zoom
                summarising: view.summarising
                onLinkHovered: link => address.text = link
            }
            Column {
                id: waiting

                visible: view.queued !== ""
                y: (view.busy ? live.height + list.spacing : 0) + list.spacing
                width: parent.width
                spacing: Tokens.space

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignRight
                    text: view.busy ? qsTr("Sent when the answer is there:") : qsTr("Not sent yet:")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignRight
                    text: view.queued
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 4
                    elide: Text.ElideRight
                    color: Tokens.muted
                    font.pointSize: Tokens.textBody * view.zoom
                }
                Row {
                    anchors.right: parent.right
                    spacing: Tokens.space

                    TextButton {
                        visible: !view.busy
                        text: qsTr("Send now")
                        activeFocusOnTab: !view.compact
                        onClicked: view.backend.sendQueued(view.chatId)
                    }
                    TextButton {
                        visible: view.busy && !view.summarising
                        text: qsTr("Stop and send now")
                        activeFocusOnTab: !view.compact
                        onClicked: view.backend.steer(view.chatId, "")
                    }
                    TextButton {
                        text: qsTr("Do not send")
                        activeFocusOnTab: !view.compact
                        onClicked: view.backend.dropQueued(view.chatId)
                    }
                }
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
