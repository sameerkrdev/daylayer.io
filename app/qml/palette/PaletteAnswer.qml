// SPDX-License-Identifier: GPL-3.0-or-later
// Quick AI (AI-047): the AI's answer in place of the whole palette, as it arrives. The title, who
// answers and where the text goes are on top; the box at the foot keeps the keyboard and takes a
// follow-up. Ctrl+K lists what can be done.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: answer

    property var backend: null // An AiBackend.
    required property PaletteModel paletteModel // It names keys.
    property var listKeys: ({}) // See Palette.qml.
    property string actionKeys: "Ctrl+K"
    property string chatId: ""
    property string output: "show" // An AiCommand's: what becomes of the answer.
    readonly property bool shown: chatId !== ""
    readonly property bool busy: view.busy
    property var items: [] // What goes along with the next message.
    property string status // A message for the user, until the next key.
    readonly property var chat: shown && backend.revision >= 0 ? backend.chat(chatId) : ({})
    // Before the first question.
    readonly property bool empty: shown && !busy && view.turns.length === 0
    // What a correction changed (AI-085): {html, changes}.
    readonly property var changes: shown && !busy ? backend.changes(chatId, lastAnswer(), Tokens.error, Tokens.focus) : ({})
    readonly property bool compares: changes.html !== undefined && view.turns.length === 2
    // What Enter does with the answer: "type", "copy", or "chat" to go on in the window (AI-170).
    readonly property string enter: output === "show" ? Preferences.aiEnter : output
    readonly property bool types: enter === "type" && shown && backend.canType()
    readonly property string takeText: enter === "chat" ? qsTr("Continue in chat") : (types ? qsTr("Paste") : qsTr("Copy"))
    signal closeWanted
    signal hideWanted // The answer is where the user wants it.

    function open(chat, kind) {
        close();
        chatId = chat;
        output = kind;
        items = backend.attached(chat);
        backend.seen(chat);
        composer.forceActiveFocus();
    }

    function close() {
        const old = chatId;
        closeMenus();
        composer.clear();
        status = "";
        items = [];
        chatId = "";
        if (old !== "")
            backend.leave(old);
    }

    function closeMenus() {
        menu.visible = false;
        models.visible = false;
        panel.visible = false;
        if (shown)
            composer.forceActiveFocus();
    }

    function attach() {
        closeMenus();
        menu.visible = true;
    }

    // Another model for what comes next, or with `again` for the last question too (AI-171).
    function chooseModel(again) {
        if (chat.locked) {
            status = qsTr("The preset answers with this model only");
            return;
        }
        closeMenus();
        models.again = again;
        models.visible = true;
    }

    // To an older question, or a newer one when negative.
    function step(by) {
        const next = backend.recentChat(chatId, by);
        if (next !== "")
            open(next, "show");
        else
            status = by > 0 ? qsTr("There is no older question") : qsTr("There is no newer question");
    }

    // Sends what is written. While an answer runs it waits for that, or stops it (`other` does what
    // the setting does not).
    function ask(other) {
        if (busy && (Preferences.aiFollowUp === "steer") !== other) {
            if (backend.steer(chatId, composer.text))
                composer.clear();
            return;
        }
        const went = backend.sendQuick(chatId, composer.text);
        if (went === "window") {
            chatId = ""; // It is the window's now.
            hideWanted();
        } else if (went !== "") {
            composer.clear();
        }
    }

    // Enter without a question: takes the answer.
    function take() {
        const text = lastAnswer();
        if (text === "")
            return;
        if (enter === "chat")
            goOn();
        else if (types)
            backend.typeText(text);
        else
            backend.copy(text);
        hideWanted();
    }

    function lastAnswer() {
        return view.lastAnswer();
    }

    // Puts dictated words into the box.
    function write(text) {
        composer.insert(composer.length, (/\S$/.test(composer.text) ? " " : "") + text);
        composer.cursorPosition = composer.length;
    }

    function scroll(pages) {
        if (compares)
            changed.contentY = Math.max(0, Math.min(changed.contentHeight - changed.height, changed.contentY + pages * changed.height));
        else
            view.scroll(pages);
    }

    function goOn() {
        const id = chatId;
        chatId = "";
        backend.continueInWindow(id);
        hideWanted();
    }

    // What can be done now, as PaletteActions lists it.
    function actions() {
        const action = (id, title, icon, keys, section) => ({
                    id: id,
                    title: title,
                    icon: icon,
                    keys: keys,
                    section: section
                });
        const has = lastAnswer() !== "";
        const kept = !busy && !empty;
        return [].concat(has ? [action("take", takeText, enter === "chat" ? "callout" : (types ? "text" : "clipboard"), "↵", "")] : [], has && (types || enter === "chat") ? [action("copy", qsTr("Copy the answer"), "clipboard", "Ctrl+C", "")] : [], busy ? [action("stop", qsTr("Stop"), "stop", "Esc", "")] : [], kept ? [action("again", qsTr("Answer again"), "redo", "Ctrl+R", "answer"), action("againWith", qsTr("Answer again with another model"), "layers", "Ctrl+Shift+R", "answer")] : [], [action("model", qsTr("Change the model"), "layers", "Ctrl+Shift+M", "chat"), action("attach", qsTr("Attach something"), "plus", "Ctrl+U", "chat")], Preferences.dictationEnabled ? [action("dictate", qsTr("Dictate"), "microphone", "Ctrl+M", "chat")] : [], [action("chat", qsTr("Continue in chat"), "callout", "Ctrl+J", "go"), action("new", qsTr("New question"), "pen", "Ctrl+N", "go"), action("older", qsTr("Older question"), "back", "Ctrl+[", "go"), action("newer", qsTr("Newer question"), "chevron", "Ctrl+]", "go")]);
    }

    function run(id) {
        panel.visible = false;
        ({
                take: () => take(),
                copy: () => {
                    backend.copy(lastAnswer());
                    status = qsTr("Copied");
                },
                stop: () => backend.stop(chatId),
                again: () => backend.regenerate(chatId),
                againWith: () => chooseModel(true),
                model: () => chooseModel(false),
                attach: () => attach(),
                dictate: () => backend.dictate(chatId),
                chat: () => goOn(),
                new: () => open(backend.newQuickChat(), "show"),
                older: () => step(1),
                newer: () => step(-1)
            })[id]();
    }

    function runByKeys(keys): bool {
        const action = keys === "" ? undefined : actions().find(entry => entry.keys === keys);
        if (action)
            run(action.id);
        return action !== undefined;
    }

    // The box's keys; what is not taken goes into the text.
    function handleKey(event): bool {
        const control = (event.modifiers & Qt.ControlModifier) !== 0;
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
        const keys = paletteModel.keysText(event.key, event.modifiers);
        const scrolls = {
            [Qt.Key_Up]: -0.2,
            [Qt.Key_Down]: 0.2,
            [Qt.Key_PageUp]: -0.9,
            [Qt.Key_PageDown]: 0.9
        };
        status = "";
        if (panel.visible)
            return panel.handleKey(event, keys);
        if ((slash.item as SlashMenu)?.handleKey(event) || (mentions.item as ToolMentions)?.handleKey(event))
            return true;
        if (keys === actionKeys) {
            panel.open(actions(), "");
            return true;
        }
        if (event.key === Qt.Key_Escape) {
            if (busy)
                backend.stop(chatId);
            else if (composer.text !== "")
                composer.clear();
            else
                closeWanted();
            return true;
        }
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (shift && !control)
                return false; // A new line.
            if (composer.text.trim() !== "")
                ask(control);
            else
                take();
            return true;
        }
        if (event.key in scrolls && (composer.lineCount < 2 || event.key === Qt.Key_PageUp || event.key === Qt.Key_PageDown)) {
            scroll(scrolls[event.key]);
            return true;
        }
        if (keys === "Ctrl+V")
            return backend.attachCopiedPicture(chatId); // Text goes into the box.
        if (keys === "Ctrl+C" && composer.selectedText !== "")
            return false;
        if (keys === "Ctrl+W") {
            hideWanted();
            return true;
        }
        if (keys === "Ctrl+C") {
            run("copy");
            return true;
        }
        return runByKeys(keys) || event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab;
    }

    radius: Tokens.paletteRadius
    color: Tokens.surface

    MouseArea {
        anchors.fill: parent // Nothing below it reacts.
        hoverEnabled: true
        onClicked: answer.closeMenus()
    }

    Item {
        id: head

        width: parent.width
        height: 56

        IconButton {
            id: back

            x: Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            icon: "back"
            label: qsTr("Back (Esc)")
            activeFocusOnTab: false
            onActivated: answer.closeWanted()
        }
        Column {
            anchors.left: back.right
            anchors.leftMargin: Tokens.padSmall
            anchors.right: onward.left
            anchors.rightMargin: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter

            Text {
                width: parent.width
                text: answer.chat.title || qsTr("Quick AI")
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textBody
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            // Who answers, and where the next message goes.
            Text {
                id: who

                width: Math.min(implicitWidth, parent.width)
                text: answer.status !== "" ? answer.status : [answer.chat.modelLabel ?? "", answer.chat.where ?? ""].filter(part => part !== "").join("  ·  ")
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: answer.status !== "" || whoMouse.containsMouse ? Tokens.text : Tokens.muted
                font.pointSize: Tokens.textHint
                Accessible.role: Accessible.Button
                Accessible.name: answer.status !== "" ? text : qsTr("%1. Changes the model").arg(text)
                Accessible.onPressAction: answer.chooseModel(false)

                MouseArea {
                    id: whoMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: answer.chooseModel(false)
                }
            }
        }
        IconButton {
            id: onward

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            icon: "callout"
            label: qsTr("Continue in chat (Ctrl+J)")
            activeFocusOnTab: false
            onActivated: answer.goOn()
        }
    }

    ChatView {
        id: view

        visible: !answer.compares
        anchors.top: head.bottom
        anchors.bottom: cards.visible ? cards.top : foot.top
        anchors.bottomMargin: Tokens.space
        x: Tokens.padLarge
        width: parent.width - 2 * x
        backend: answer.backend
        chatId: answer.chatId
        compact: true
    }
    Flickable {
        id: changed

        visible: answer.compares
        anchors.fill: view
        contentHeight: comparison.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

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
    Text {
        visible: answer.empty
        anchors.centerIn: view
        width: Math.min(view.width, 420)
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        text: answer.items.length > 0 ? qsTr("Type your question. What is attached goes along when you press Enter, not before.") : qsTr("Type a question and press Enter. Nothing is sent before that.")
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }
    AttachmentCards {
        id: cards

        visible: items.length > 0
        x: Tokens.padLarge
        anchors.bottom: foot.top
        anchors.bottomMargin: Tokens.space
        width: parent.width - 2 * x
        items: answer.items
        removable: true
        compact: true
        onRemoved: index => answer.backend.detach(answer.chatId, index)
    }

    // The box to write in, between the buttons for attaching and for the actions.
    Item {
        id: foot

        anchors.bottom: parent.bottom
        width: parent.width
        height: box.height + 2 * Tokens.padMedium

        IconButton {
            id: attachButton

            x: Tokens.padMedium
            anchors.verticalCenter: box.verticalCenter
            width: 36
            height: 36
            radius: 18
            bordered: true
            icon: "plus"
            label: qsTr("Attach something (Ctrl+U)")
            checked: menu.visible
            activeFocusOnTab: false
            onActivated: menu.visible ? answer.closeMenus() : answer.attach()
        }
        Rectangle {
            id: box

            anchors.left: attachButton.right
            anchors.leftMargin: Tokens.padSmall
            anchors.right: actionsButton.left
            anchors.rightMargin: Tokens.padSmall
            y: Tokens.padMedium
            height: Math.max(36, writing.height + 2 * Tokens.padSmall)
            radius: 18
            color: Tokens.canvas
            border.color: Tokens.border

            Flickable {
                id: writing

                function follow(r) {
                    if (contentY >= r.y)
                        contentY = r.y;
                    else if (contentY + height <= r.y + r.height)
                        contentY = r.y + r.height - height;
                }

                x: Tokens.padMedium
                anchors.verticalCenter: parent.verticalCenter
                width: (enterAction.visible ? enterAction.x : parent.width) - x - Tokens.padSmall
                height: Math.min(composer.contentHeight, 110)
                contentHeight: composer.contentHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                ScrollThumb {}

                TextEdit {
                    id: composer

                    width: writing.width
                    height: Math.max(writing.height, contentHeight)
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    selectByMouse: true
                    color: Tokens.text
                    selectionColor: Tokens.focus
                    selectedTextColor: Tokens.surface
                    font.pointSize: Tokens.textBody
                    Accessible.role: Accessible.EditableText
                    Accessible.name: answer.empty ? qsTr("Ask anything, @ for a tool, / for more") : qsTr("Ask a follow-up, @ for a tool, / for more")
                    Accessible.description: who.text
                    onCursorRectangleChanged: writing.follow(cursorRectangle)
                    Keys.onPressed: event => event.accepted = answer.handleKey(event)

                    Text {
                        visible: composer.length === 0
                        width: parent.width
                        text: composer.Accessible.name
                        elide: Text.ElideRight
                        color: Tokens.muted
                        font: composer.font
                        Accessible.ignored: true
                    }
                }
            }
            FooterAction {
                id: enterAction

                visible: answer.busy || !answer.empty || composer.text !== ""
                anchors.right: parent.right
                anchors.rightMargin: 5
                text: composer.text !== "" ? qsTr("Ask") : (answer.busy ? qsTr("Stop") : answer.takeText)
                keys: composer.text === "" && answer.busy ? "Esc" : "↵"
                onActivated: {
                    if (composer.text !== "")
                        answer.ask(false);
                    else
                        answer.run(answer.busy ? "stop" : "take");
                }
            }
        }
        IconButton {
            id: actionsButton

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padMedium
            anchors.verticalCenter: box.verticalCenter
            width: 36
            height: 36
            radius: 18
            bordered: true
            icon: "bullets"
            label: qsTr("Actions (%1)").arg(answer.actionKeys)
            checked: panel.visible
            activeFocusOnTab: false
            onActivated: {
                const opens = !panel.visible;
                answer.closeMenus();
                if (opens)
                    panel.open(answer.actions(), "");
            }
        }
    }

    // Loaded only where there is an AI: `backend` is null on other systems.
    Loader {
        id: slash

        active: answer.backend !== null
        anchors.bottom: foot.top
        x: box.x

        sourceComponent: SlashMenu {
            backend: answer.backend
            input: composer
            chatId: answer.chatId
            locked: answer.chat.locked === true
        }
    }
    Loader {
        id: mentions

        active: answer.backend !== null
        anchors.bottom: foot.top
        x: box.x

        sourceComponent: ToolMentions {
            tools: answer.backend.tools
            input: composer
        }
    }
    Loader {
        id: menu

        visible: false
        active: answer.backend !== null
        x: Tokens.padMedium
        anchors.bottom: foot.top
        height: Math.min(300, foot.y - Tokens.padSmall)

        sourceComponent: AttachMenu {
            backend: answer.backend
            chatId: answer.chatId
            onClosed: answer.closeMenus()
        }
    }
    Loader {
        id: models

        property bool again: false

        visible: false
        active: answer.backend !== null
        x: Tokens.padMedium
        y: head.height
        height: Math.min(320, foot.y - y)

        sourceComponent: ModelPicker {
            backend: answer.backend
            current: answer.chat.model ?? ""
            onClosed: answer.closeMenus()
            onChosen: ref => {
                answer.backend.setChatModel(answer.chatId, ref);
                if (models.again)
                    answer.backend.regenerate(answer.chatId);
                closed();
            }
        }
    }
    PaletteActions {
        id: panel

        listKeys: answer.listKeys
        ownKeys: true
        mostHeight: Math.min(answer.height - Tokens.padSmall, 8 * Tokens.paletteRowHeight)
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padSmall
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Tokens.padSmall
        onChosen: index => answer.run(actions[index].id)
        onKeysPressed: keys => answer.runByKeys(keys)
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
            answer.status = text;
        }
        function onFinished(id, ok) {
            if (id === answer.chatId && answer.Window.active)
                answer.backend.seen(id);
            if (id === answer.chatId && ok && answer.output === "copy") {
                answer.backend.copy(view.lastAnswer());
                answer.status = qsTr("Copied");
            }
        }

        target: answer.backend
    }
}
