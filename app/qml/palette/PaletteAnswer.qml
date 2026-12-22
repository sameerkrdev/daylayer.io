// SPDX-License-Identifier: GPL-3.0-or-later
// Quick AI (AI-047): the AI's answer in place of the palette's results, as it arrives. The search
// field stays the keyboard's and takes a follow-up.
import QtQuick
import Daylayer

Rectangle {
    id: answer

    property var backend: null // An AiBackend.
    property string chatId: ""
    property string output: "show" // An AiCommand's: what becomes of the answer.
    readonly property bool shown: chatId !== ""
    readonly property bool busy: view.busy
    readonly property bool types: output === "type" && shown && backend.canType()
    // Where the next message goes.
    readonly property string where: shown && backend.revision >= 0 ? backend.chat(chatId).where : ""
    signal copied

    function open(chat, kind) {
        close();
        chatId = chat;
        output = kind;
    }

    function close() {
        const old = chatId;
        chatId = "";
        if (old !== "")
            backend.leave(old);
    }

    // Enter: takes the answer. False while there is none.
    function take() {
        const text = view.lastAnswer();
        if (text === "")
            return false;
        if (types)
            backend.typeText(text);
        else
            backend.copy(text);
        return true;
    }

    function lastAnswer() {
        return view.lastAnswer();
    }

    function scroll(pages) {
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

        anchors.fill: parent
        anchors.leftMargin: Tokens.padLarge
        anchors.rightMargin: Tokens.padLarge
        backend: answer.backend
        chatId: answer.chatId
        compact: true
    }
    Connections {
        function onFinished(id, ok) {
            if (id === answer.chatId && ok && answer.output === "copy") {
                answer.backend.copy(view.lastAnswer());
                answer.copied();
            }
        }

        target: answer.backend
    }
}
