// SPDX-License-Identifier: GPL-3.0-or-later
// Quick AI (AI-047): the AI's answer in place of the palette's results, as it arrives. The search
// field stays the keyboard's and takes a follow-up.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: answer

    property var backend: null // An AiBackend.
    property string chatId: ""
    property string output: "show" // An AiCommand's: what becomes of the answer.
    readonly property bool shown: chatId !== ""
    readonly property bool busy: view.busy
    readonly property bool attaching: menu.visible
    property var items: [] // What goes along with the next message.
    // Before the first question.
    readonly property bool empty: shown && !busy && view.turns.length === 0
    // What a correction changed (AI-085): {html, changes}.
    readonly property var changes: shown && !busy ? backend.changes(chatId, lastAnswer(), Tokens.error, Tokens.focus) : ({})
    readonly property bool compares: changes.html !== undefined && view.turns.length === 2
    // What Enter does with the answer: "copy", "type", or "chat" to go on in the window (AI-170).
    readonly property string enter: output === "show" ? Preferences.aiEnter : output
    readonly property bool types: enter === "type" && shown && backend.canType()
    // Where the next message goes.
    readonly property string where: shown && backend.revision >= 0 ? backend.chat(chatId).where : ""
    signal copied
    signal said(string text) // A message for the user.
    signal attached // A menu closed: the keyboard goes back.

    function open(chat, kind) {
        close();
        chatId = chat;
        output = kind;
        items = backend.attached(chat);
        backend.seen(chat);
    }

    function attach() {
        models.visible = false;
        menu.visible = true;
    }

    // Another model for what comes next, or with `again` for the last question too (AI-171).
    function chooseModel(again) {
        if (backend.chat(chatId).locked) {
            said(qsTr("The preset answers with this model only"));
            return;
        }
        menu.visible = false;
        models.again = again;
        models.visible = true;
    }

    // To an older question, or a newer one when negative.
    function step(by) {
        const next = backend.recentChat(chatId, by);
        if (next !== "")
            open(next, "show");
        else
            said(by > 0 ? qsTr("There is no older question") : qsTr("There is no newer question"));
    }

    function close() {
        const old = chatId;
        menu.visible = false;
        models.visible = false;
        items = [];
        chatId = "";
        if (old !== "")
            backend.leave(old);
    }

    // Enter: takes the answer. False while there is none.
    function take() {
        const text = view.lastAnswer();
        if (text === "")
            return false;
        if (enter === "chat")
            goOn();
        else if (types)
            backend.typeText(text);
        else
            backend.copy(text);
        return true;
    }

    function lastAnswer() {
        return view.lastAnswer();
    }

    function scroll(pages) {
        if (compares)
            changed.contentY = Math.max(0, Math.min(changed.contentHeight - changed.height, changed.contentY + pages * changed.height));
        else
            view.scroll(pages);
    }

    function goOn() {
        const chat = chatId;
        chatId = "";
        backend.continueInWindow(chat);
    }

    color: Tokens.surface

    ChatView {
        id: view

        visible: !answer.compares
        anchors.fill: parent
        anchors.bottomMargin: cards.visible ? cards.height + Tokens.padSmall : 0
        anchors.leftMargin: Tokens.padLarge
        anchors.rightMargin: Tokens.padLarge
        backend: answer.backend
        chatId: answer.chatId
        compact: true
    }
    Flickable {
        id: changed

        visible: answer.compares
        anchors.fill: parent
        anchors.margins: Tokens.padLarge
        contentHeight: comparison.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: comparison

            width: parent.width
            spacing: Tokens.padMedium

            Text {
                width: parent.width
                text: answer.changes.changes > 0 ? qsTr("Crossed out goes, underlined is new:") : qsTr("Nothing to correct")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            Text {
                width: parent.width
                text: answer.changes.html ?? ""
                textFormat: Text.RichText
                wrapMode: Text.Wrap
                color: Tokens.text
                font.pointSize: Tokens.textBody
                Accessible.name: view.lastAnswer()
            }
        }
    }
    Column {
        visible: answer.empty && !menu.visible && !models.visible
        anchors.centerIn: parent
        width: Math.min(parent.width - 2 * Tokens.padLarge, 420)
        spacing: Tokens.space

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: answer.items.length > 0 ? qsTr("Type your question. What is attached goes along when you press Enter, not before.") : qsTr("Nothing is attached yet. Ctrl+U attaches something, or just type a question.")
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
    }
    AttachmentCards {
        id: cards

        visible: items.length > 0
        x: Tokens.padLarge
        anchors.bottom: parent.bottom
        width: parent.width - 2 * x
        items: answer.items
        removable: true
        compact: true
        onRemoved: index => answer.backend.detach(answer.chatId, index)
    }
    // Loaded only where there is an AI: `backend` is null on other systems.
    Loader {
        id: menu

        visible: false
        active: answer.backend !== null
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Tokens.padSmall
        height: Math.min(300, parent.height - 2 * Tokens.padSmall)

        sourceComponent: AttachMenu {
            backend: answer.backend
            chatId: answer.chatId
            onClosed: {
                menu.visible = false;
                answer.attached();
            }
        }
    }
    Loader {
        id: models

        property bool again: false

        visible: false
        active: answer.backend !== null
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Tokens.padSmall
        height: Math.min(300, parent.height - 2 * Tokens.padSmall)

        sourceComponent: ModelPicker {
            backend: answer.backend
            current: answer.shown && answer.backend.revision >= 0 ? answer.backend.chat(answer.chatId).model ?? "" : ""
            onClosed: {
                models.visible = false;
                answer.attached();
            }
            onChosen: ref => {
                answer.backend.setChatModel(answer.chatId, ref);
                if (models.again)
                    answer.backend.regenerate(answer.chatId);
                closed();
            }
        }
    }
    Connections {
        function onAttachmentsChanged(id) {
            if (id === answer.chatId)
                answer.items = answer.backend.attached(id);
        }
        function onChanged() {
            if (answer.shown)
                answer.items = answer.backend.attached(answer.chatId);
        }
        function onMessage(text) {
            if (answer.shown)
                answer.said(text);
        }
        function onFinished(id, ok) {
            if (id === answer.chatId && answer.Window.active)
                answer.backend.seen(id);
            if (id === answer.chatId && ok && answer.output === "copy") {
                answer.backend.copy(view.lastAnswer());
                answer.copied();
            }
        }

        target: answer.backend
    }
}
