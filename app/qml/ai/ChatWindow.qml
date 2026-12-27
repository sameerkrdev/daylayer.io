// SPDX-License-Identifier: GPL-3.0-or-later
// The AI chat window (AI-045 to AI-049, AI-080 to AI-091, AI-160 to AI-175): the chats on the left,
// the open one on
// the right and the box to write in below, which always says where the text goes and what goes
// along. Enter sends (or Ctrl+Enter, by a setting), Shift+Enter starts a line, Ctrl+N a new chat,
// Ctrl+R answers again, Ctrl+F searches in the chat and Ctrl+Shift+F the chats, Ctrl+1 to 9 opens
// one of the first chats, Ctrl+U attaches, Ctrl+M dictates, Ctrl+Shift+Enter stops the answer and
// sends at once, Ctrl+Shift+D marks the chat as unread, Ctrl++ and Ctrl+- change the size of the text, Escape
// stops an answer. The companion finds this window by the end of its title.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property AiBackend backend
    property string chatId
    property string popup: "" // "model", "preset", "more", "attach" or "project" while it is open.
    property string project: "" // Only the chats of this project are listed.
    property bool renaming: false
    property bool deleting: false // The delete button was pressed once.
    property int editing: -1 // The message being edited.
    property string notice
    property string shelf: "" // "archived" or "deleted" while those are listed.
    property bool finding: false
    property int hit: -1 // The place in `hits` that shows.
    property var items: [] // What goes along with the next message.
    property string dragging: "" // The chat that is dragged to a project.
    readonly property var hits: {
        const words = findBox.text.trim().toLowerCase();
        return finding && words !== "" ? view.turns.map((turn, index) => turn.text.toLowerCase().includes(words) ? index : -1).filter(index => index >= 0) : [];
    }
    // Read again with each revision. The compiler drops a property that is read but not used.
    readonly property var chat: backend.revision >= 0 ? backend.chat(chatId) : ({})
    readonly property bool usesTools: chat.tools === true && !chat.toolsProblem
    readonly property var chats: backend.revision >= 0 ? backend.findChats(search.text, shelf, project) : []

    function startNew() {
        chatId = backend.newChat("");
        if (project !== "")
            backend.setChatProject(chatId, project);
        composer.forceActiveFocus();
    }

    function projectName(id) {
        return backend.tools.projects.find(entry => entry.id === id)?.name ?? "";
    }

    function send() {
        if (composer.text.trim() === "" || !backend.send(chatId, composer.text, editing))
            return;
        editing = -1;
        composer.clear();
    }

    // While an answer runs: stops it, keeps what there is of it, and sends.
    function steer() {
        if (editing >= 0)
            send();
        else if (composer.text.trim() !== "" && backend.steer(chatId, composer.text))
            composer.clear();
    }

    // Text for the message box, after what is there. Also for C++.
    function write(text: string): void {
        composer.cursorPosition = composer.length;
        composer.insert(composer.length, (composer.length > 0 && !/\s$/.test(composer.text) ? " " : "") + text);
        composer.forceActiveFocus();
    }

    function markUnread() {
        backend.markUnread(chatId);
        startNew(); // The open chat counts as read.
    }

    function edit(index, text) {
        editing = index;
        composer.text = text;
        composer.cursorPosition = composer.length;
        composer.forceActiveFocus();
    }

    // Closes the open menu, stops the answer, or gives up editing.
    function stopOrGiveUp() {
        if (popup !== "") {
            popup = "";
        } else if (chat.busy) {
            backend.stop(chatId);
        } else if (editing >= 0) {
            editing = -1;
            composer.clear();
        }
        composer.forceActiveFocus();
    }

    // Goes to the next (`step` 1) or previous message that has the words.
    function findNext(step) {
        if (hits.length === 0)
            return;
        hit = (hit + step + hits.length) % hits.length;
        view.mark(hits[hit]);
    }

    function endFinding() {
        finding = false;
        hit = -1;
        view.mark(-1);
        composer.forceActiveFocus();
    }

    function zoomBy(step) {
        Preferences.aiZoom = step === 0 ? 1 : Math.max(0.7, Math.min(2, Math.round((Preferences.aiZoom + step) * 10) / 10));
    }

    function stayAbove(above) {
        Preferences.aiOnTop = above;
        backend.aboveWanted(above);
    }

    function finishRenaming(save) {
        if (save)
            backend.rename(chatId, titleBox.text);
        renaming = false;
        composer.forceActiveFocus();
    }

    function remove() {
        // Once, it goes to the recently deleted ones; from there for good, which is asked.
        if (chat.deleted && !deleting) {
            deleting = true;
            return;
        }
        backend.removeChat(chatId);
        startNew();
    }

    title: chat.title ? qsTr("%1 – AI chat").arg(chat.title) : qsTr("AI chat")
    width: 960
    height: 680
    minimumWidth: 640
    minimumHeight: 420
    color: Tokens.surface
    onChatIdChanged: {
        popup = "";
        renaming = false;
        deleting = false;
        if (editing >= 0)
            composer.text = ""; // It belongs to the other chat.
        editing = -1;
        finding = false;
        hit = -1;
        items = backend.attached(chatId);
        backend.seen(chatId);
        composer.forceActiveFocus();
    }
    onActiveChanged: if (active) {
        backend.seen(chatId);
        if (popup === "" && !renaming && !finding)
            composer.forceActiveFocus();
    }
    // GNOME on Wayland leaves this to the companion; X11 takes the flag.
    flags: Qt.Window | (Preferences.aiOnTop && Qt.platform.pluginName === "xcb" ? Qt.WindowStaysOnTopHint : 0)

    Shortcut {
        sequence: "Ctrl+N"
        onActivated: root.startNew()
    }
    Shortcut {
        sequence: "Ctrl+R"
        enabled: root.chat.started && !root.chat.busy
        onActivated: root.backend.regenerate(root.chatId)
    }
    Shortcut {
        sequence: "Ctrl+Shift+F"
        onActivated: search.forceActiveFocus()
    }
    Shortcut {
        sequence: "Ctrl+F"
        enabled: root.chat.started
        onActivated: {
            root.finding = true;
            findBox.forceActiveFocus();
            findBox.selectAll();
        }
    }
    Shortcut {
        sequence: "Ctrl+M"
        enabled: Preferences.dictationEnabled
        onActivated: root.backend.dictate(root.chatId)
    }
    Shortcut {
        sequence: "Ctrl+Shift+D"
        enabled: root.chat.started === true && !root.chat.busy
        onActivated: root.markUnread()
    }
    Shortcut {
        sequence: "Ctrl+U"
        onActivated: root.popup = root.popup === "attach" ? "" : "attach"
    }
    Shortcut {
        sequences: ["Ctrl++", "Ctrl+="]
        onActivated: root.zoomBy(0.1)
    }
    Shortcut {
        sequence: "Ctrl+-"
        onActivated: root.zoomBy(-0.1)
    }
    Shortcut {
        sequence: "Ctrl+0"
        onActivated: root.zoomBy(0)
    }
    Instantiator {
        model: 9

        Shortcut {
            required property int index

            sequence: "Ctrl+" + (index + 1)
            enabled: root.chats.length > index
            onActivated: root.chatId = root.chats[index].id
        }
    }
    Shortcut {
        sequence: "Ctrl+W"
        onActivated: root.close()
    }
    Shortcut {
        sequence: "Escape"
        enabled: !root.renaming && !root.finding
        onActivated: root.stopOrGiveUp()
    }
    Connections {
        function onMessage(text: string) {
            root.notice = text;
            noticeEnd.restart();
        }
        function onAttachmentsChanged(id: string) {
            if (id === root.chatId)
                root.items = root.backend.attached(id);
        }
        function onChanged() {
            root.items = root.backend.attached(root.chatId);
        }
        function onDictated(id: string, text: string, window: bool) {
            if (window && id === root.chatId)
                root.write(text);
        }
        function onFinished(id: string, ok: bool) {
            if (id === root.chatId && root.active)
                root.backend.seen(id);
        }

        target: root.backend
    }
    Timer {
        id: noticeEnd

        interval: 6000
        onTriggered: root.notice = ""
    }

    // The chats.
    Rectangle {
        id: side

        x: Tokens.padSmall
        y: Tokens.padSmall
        width: 227
        height: parent.height - 2 * y
        radius: Tokens.radiusTransient
        color: Tokens.side
        border.color: Tokens.border

        Rectangle {
            id: searchBox

            x: Tokens.padSmall
            y: Tokens.padSmall
            width: parent.width - 2 * x - newButton.width - Tokens.space
            height: 32
            radius: height / 2
            color: Tokens.canvas
            border.color: search.activeFocus ? Tokens.focus : Tokens.border

            TextInput {
                id: search

                anchors.fill: parent
                anchors.leftMargin: Tokens.padMedium
                anchors.rightMargin: Tokens.padMedium
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                color: Tokens.text
                selectionColor: Tokens.focus
                selectedTextColor: Tokens.surface
                font.pointSize: Tokens.textBody
                activeFocusOnTab: true
                Accessible.role: Accessible.EditableText
                Accessible.name: qsTr("Search chats")

                Text {
                    visible: search.text === ""
                    anchors.verticalCenter: parent.verticalCenter
                    text: search.Accessible.name
                    color: Tokens.muted
                    font: search.font
                    Accessible.ignored: true
                }
            }
        }
        IconButton {
            id: newButton

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padSmall
            y: Tokens.padSmall
            icon: "plus"
            label: qsTr("New chat (Ctrl+N)")
            onActivated: root.startNew()
        }
        IconButton {
            id: projectBox

            visible: root.backend.tools.projects.length > 0
            x: Tokens.padSmall
            anchors.top: searchBox.bottom
            anchors.topMargin: Tokens.space
            icon: "folder"
            text: root.projectName(root.project) || qsTr("All chats")
            label: qsTr("Show the chats of a project")
            checked: root.project !== ""
            // Goes through them; the list is short.
            onActivated: {
                const ids = [""].concat(root.backend.tools.projects.map(entry => entry.id));
                root.project = ids[(ids.indexOf(root.project) + 1) % ids.length];
            }
        }
        ListView {
            id: chatList

            x: Tokens.padSmall
            anchors.top: projectBox.visible ? projectBox.bottom : searchBox.bottom
            anchors.topMargin: Tokens.padSmall
            anchors.bottom: shelves.top
            anchors.bottomMargin: Tokens.padSmall
            width: parent.width - 2 * x
            clip: true
            spacing: 2
            model: root.chats
            boundsBehavior: Flickable.StopAtBounds
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Chats")

            delegate: Rectangle {
                id: entry

                required property var modelData
                readonly property bool shown: modelData.id === root.chatId

                width: ListView.view.width
                height: 32
                radius: Tokens.radiusControl
                color: shown ? Tokens.selected : (entryMouse.containsMouse ? Tokens.elevated : "transparent")
                border.color: Tokens.focus
                border.width: activeFocus ? Tokens.focusWidth : 0
                activeFocusOnTab: true
                Accessible.role: Accessible.ListItem
                Accessible.name: modelData.unread ? qsTr("%1, not read yet").arg(modelData.title) : modelData.title
                Accessible.selected: shown
                Accessible.onPressAction: root.chatId = modelData.id
                Keys.onReturnPressed: root.chatId = modelData.id
                Keys.onSpacePressed: root.chatId = modelData.id
                Component.onDestruction: if (entryMouse.drag.active)
                    root.dragging = ""

                Text {
                    x: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - 2 * x - (mark.visible || entry.modelData.unread ? 20 : 0)
                    text: entry.modelData.title
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: entry.modelData.unread ? Font.Bold : Font.Normal
                }
                Rectangle {
                    visible: entry.modelData.unread && !mark.visible
                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padSmall + 3
                    anchors.verticalCenter: parent.verticalCenter
                    width: 8
                    height: 8
                    radius: 4
                    color: Tokens.focus
                }
                Icon {
                    id: mark

                    visible: entry.modelData.pinned || entry.modelData.busy
                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    width: 14
                    height: 14
                    name: entry.modelData.busy ? "timer" : "star"
                    color: Tokens.muted
                }
                MouseArea {
                    id: entryMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    // To a project, when there are any; the list would scroll instead.
                    preventStealing: drag.target !== null
                    drag.target: root.backend.tools.projects.length > 0 ? carried : null
                    drag.onActiveChanged: if (drag.active)
                        root.dragging = entry.modelData.id
                    onPressed: mouse => {
                        const at = mapToItem(carried.parent, mouse.x, mouse.y);
                        carried.x = at.x + Tokens.padSmall;
                        carried.y = at.y + Tokens.padSmall;
                        carriedTitle.text = entry.modelData.title;
                    }
                    onReleased: if (root.dragging !== "") {
                        carried.Drag.drop();
                        root.dragging = "";
                    }
                    onCanceled: root.dragging = ""
                    onClicked: root.chatId = entry.modelData.id
                }
            }
        }
        Row {
            id: shelves

            x: Tokens.padSmall
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Tokens.padSmall
            spacing: 2

            IconButton {
                icon: "callout"
                label: qsTr("Chats")
                checked: root.shelf === ""
                onActivated: root.shelf = ""
            }
            IconButton {
                icon: "folder"
                label: qsTr("Archived chats")
                checked: root.shelf === "archived"
                onActivated: root.shelf = "archived"
            }
            IconButton {
                icon: "trash"
                label: qsTr("Recently deleted chats")
                checked: root.shelf === "deleted"
                onActivated: root.shelf = "deleted"
            }
        }
        Text {
            visible: root.chats.length === 0
            anchors.centerIn: parent
            width: parent.width - 2 * Tokens.padLarge
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: search.text !== "" ? qsTr("No chat has these words") : root.shelf === "archived" ? qsTr("No chat is archived") : root.shelf === "deleted" ? qsTr("Deleted chats are kept here for 30 days") : (Preferences.aiHistory ? qsTr("Your chats are listed here") : qsTr("Chats are not saved. They go when Daylayer ends"))
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }

    Item {
        id: main

        x: side.x + side.width
        width: parent.width - x
        height: parent.height

        // The title and what can be done with the chat.
        Item {
            id: head

            x: Tokens.padLarge
            width: parent.width - 2 * x
            height: 52

            Text {
                visible: !root.renaming
                anchors.verticalCenter: parent.verticalCenter
                width: headButtons.x - Tokens.padMedium
                text: root.chat.title || qsTr("New chat")
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textBody
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            TextArea {
                id: titleBox

                visible: root.renaming
                anchors.verticalCenter: parent.verticalCenter
                width: headButtons.x - Tokens.padMedium
                singleLine: true
                label: qsTr("The chat's name")
                onAccepted: root.finishRenaming(true)
                Keys.onEscapePressed: root.finishRenaming(false)
            }
            Row {
                id: headButtons

                visible: root.chat.started
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                IconButton {
                    icon: "star"
                    label: root.chat.pinned ? qsTr("Unpin the chat") : qsTr("Pin the chat")
                    checked: root.chat.pinned
                    filledIcon: root.chat.pinned
                    onActivated: root.backend.setPinned(root.chatId, !root.chat.pinned)
                }
                IconButton {
                    icon: root.renaming ? "check" : "pen"
                    label: root.renaming ? qsTr("Save the name") : qsTr("Rename the chat")
                    onActivated: {
                        if (root.renaming) {
                            root.finishRenaming(true);
                        } else {
                            titleBox.text = root.chat.title;
                            root.renaming = true;
                            titleBox.edit();
                        }
                    }
                }
                IconButton {
                    visible: !root.chat.deleted && !root.chat.busy
                    icon: "bell"
                    label: qsTr("Mark as unread (Ctrl+Shift+D)")
                    onActivated: root.markUnread()
                }
                IconButton {
                    icon: "clipboard"
                    label: qsTr("Copy the whole chat")
                    onActivated: root.backend.copyChat(root.chatId)
                }
                IconButton {
                    visible: !root.chat.deleted
                    icon: "folder"
                    label: root.chat.archived ? qsTr("Take the chat out of the archive") : qsTr("Archive the chat")
                    checked: root.chat.archived
                    onActivated: root.backend.setArchived(root.chatId, !root.chat.archived)
                }
                IconButton {
                    visible: root.chat.deleted
                    icon: "undo"
                    text: qsTr("Restore")
                    label: qsTr("Restore the chat")
                    onActivated: root.backend.restoreChat(root.chatId)
                }
                IconButton {
                    icon: "trash"
                    text: root.deleting ? qsTr("For good?") : ""
                    label: root.deleting ? qsTr("Press again to delete the chat for good") : root.chat.deleted ? qsTr("Delete the chat for good") : qsTr("Delete the chat")
                    iconColor: root.deleting ? Tokens.error : Tokens.text
                    onActivated: root.remove()
                }
            }
        }

        // Finding words in the open chat.
        Rectangle {
            id: findBar

            visible: root.finding
            x: Tokens.padLarge
            anchors.top: head.bottom
            width: parent.width - 2 * x
            height: Tokens.toolHeight + Tokens.space
            radius: Tokens.radiusControl
            color: Tokens.canvas
            border.color: findBox.activeFocus ? Tokens.focus : Tokens.border

            TextInput {
                id: findBox

                anchors.left: parent.left
                anchors.leftMargin: Tokens.padMedium
                anchors.right: findCount.left
                anchors.verticalCenter: parent.verticalCenter
                clip: true
                color: Tokens.text
                selectionColor: Tokens.focus
                selectedTextColor: Tokens.surface
                font.pointSize: Tokens.textBody
                activeFocusOnTab: true
                Accessible.role: Accessible.EditableText
                Accessible.name: qsTr("Find in this chat")
                onTextEdited: {
                    root.hit = -1;
                    root.findNext(1);
                }
                Keys.onReturnPressed: event => root.findNext(event.modifiers & Qt.ShiftModifier ? -1 : 1)
                Keys.onUpPressed: root.findNext(-1)
                Keys.onDownPressed: root.findNext(1)
                Keys.onEscapePressed: root.endFinding()

                Text {
                    visible: findBox.text === ""
                    text: findBox.Accessible.name
                    color: Tokens.muted
                    font: findBox.font
                    Accessible.ignored: true
                }
            }
            Text {
                id: findCount

                anchors.right: findClose.left
                anchors.rightMargin: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                text: findBox.text === "" ? "" : (root.hits.length === 0 ? qsTr("Not found") : qsTr("Message %1 of %2").arg(root.hit + 1).arg(root.hits.length))
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            IconButton {
                id: findClose

                anchors.right: parent.right
                anchors.rightMargin: Tokens.space
                anchors.verticalCenter: parent.verticalCenter
                icon: "close"
                label: qsTr("End the search (Esc)")
                onActivated: root.endFinding()
            }
        }
        ChatView {
            id: view

            x: Tokens.padLarge
            anchors.top: findBar.visible ? findBar.bottom : head.bottom
            anchors.bottom: noticeText.visible ? noticeText.top : (cards.visible ? cards.top : composerBox.top)
            anchors.bottomMargin: Tokens.padSmall
            width: parent.width - 2 * x
            backend: root.backend
            chatId: root.chatId
            zoom: Preferences.aiZoom
            onEditWanted: (index, text) => root.edit(index, text)
            onBranchWanted: index => root.chatId = root.backend.branch(root.chatId, index)
        }
        Column {
            visible: !root.chat.started
            anchors.centerIn: view
            width: Math.min(view.width, 420)
            spacing: Tokens.padSmall

            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: root.chat.modelLabel ? qsTr("Ask %1").arg(root.chat.modelLabel) : qsTr("Nothing can answer yet")
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                color: Tokens.text
                font.pointSize: Tokens.textTitle
                font.weight: Font.Bold
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: root.chat.modelLabel ? (root.usesTools ? qsTr("Answers can be wrong. The AI may read with the tools you turned on, and asks before it changes or sends anything. @ chooses a tool.") : qsTr("Answers can be wrong. The AI cannot see or do anything on your computer; it gets only what you write here and what you attach.")) : qsTr("Turn AI answers on and choose a model in Daylayer's settings, AI answers.")
                color: Tokens.muted
                font.pointSize: Tokens.textBody
            }
        }

        Text {
            id: noticeText

            x: Tokens.padLarge
            anchors.bottom: cards.visible ? cards.top : composerBox.top
            anchors.bottomMargin: Tokens.padSmall
            width: parent.width - 2 * x
            visible: text !== ""
            text: root.editing >= 0 ? qsTr("Editing: the messages after it go when you send. Escape cancels.") : root.notice
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: Tokens.muted
            font.pointSize: Tokens.textHint
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }

        ToolCards {
            id: cards

            x: Tokens.padLarge
            anchors.bottom: composerBox.top
            anchors.bottomMargin: Tokens.padSmall
            width: parent.width - 2 * x
            tools: root.backend.tools
            chatId: root.chatId
        }
        Rectangle {
            id: composerBox

            x: Tokens.padLarge
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Tokens.padLarge
            width: parent.width - 2 * x
            height: writing.y + writing.height + bar.height + Tokens.padSmall
            radius: Tokens.radiusTransient
            color: Tokens.canvas
            border.color: composer.activeFocus ? Tokens.focus : Tokens.border
            border.width: composer.activeFocus ? Tokens.focusWidth : 1

            AttachmentCards {
                id: attached

                visible: items.length > 0
                x: Tokens.padSmall
                y: Tokens.padSmall
                width: parent.width - 2 * x
                items: root.items
                removable: true
                onRemoved: index => root.backend.detach(root.chatId, index)
            }
            Flickable {
                id: writing

                function follow(r) {
                    if (contentY >= r.y)
                        contentY = r.y;
                    else if (contentY + height <= r.y + r.height)
                        contentY = r.y + r.height - height;
                }

                x: Tokens.padLarge
                y: Tokens.padSmall + 2 + (attached.visible ? attached.height + Tokens.space : 0)
                width: parent.width - 2 * x
                height: Math.min(180, Math.max(28, composer.contentHeight))
                contentHeight: composer.contentHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds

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
                    activeFocusOnTab: true
                    Accessible.role: Accessible.EditableText
                    Accessible.name: qsTr("Write a message")
                    Accessible.description: whereText.text
                    KeyNavigation.priority: KeyNavigation.BeforeItem
                    KeyNavigation.tab: mentions.open || slash.open ? null : attachButton
                    onCursorRectangleChanged: writing.follow(cursorRectangle)
                    // The text box keeps it from the shortcut.
                    Keys.onEscapePressed: {
                        if (mentions.open)
                            mentions.dropped = true;
                        else if (slash.open)
                            slash.dropped = true;
                        else
                            root.stopOrGiveUp();
                    }
                    Keys.onPressed: event => {
                        const control = (event.modifiers & Qt.ControlModifier) !== 0;
                        if (mentions.open && [Qt.Key_Up, Qt.Key_Down, Qt.Key_Tab, Qt.Key_Return, Qt.Key_Enter].includes(event.key)) {
                            if (event.key === Qt.Key_Up || event.key === Qt.Key_Down)
                                mentions.move(event.key === Qt.Key_Up ? -1 : 1);
                            else
                                mentions.take(mentions.names[mentions.current]);
                            event.accepted = true;
                            return;
                        }
                        if (slash.open && [Qt.Key_Up, Qt.Key_Down, Qt.Key_Tab, Qt.Key_Return, Qt.Key_Enter].includes(event.key)) {
                            if (event.key === Qt.Key_Up || event.key === Qt.Key_Down)
                                slash.move(event.key === Qt.Key_Up ? -1 : 1);
                            else
                                slash.take(slash.current);
                            event.accepted = true;
                            return;
                        }
                        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                            if (control && (event.modifiers & Qt.ShiftModifier)) {
                                root.steer();
                                event.accepted = true;
                                return;
                            }
                            const sends = Preferences.aiSendKey === "control" ? control : !(event.modifiers & Qt.ShiftModifier);
                            if (sends)
                                root.send();
                            event.accepted = sends;
                        } else if (control && event.key === Qt.Key_V) {
                            event.accepted = root.backend.attachCopiedPicture(root.chatId);
                        }
                    }

                    Text {
                        visible: composer.length === 0
                        text: composer.Accessible.name
                        color: Tokens.muted
                        font: composer.font
                        Accessible.ignored: true
                    }
                }
            }
            Item {
                id: bar

                x: Tokens.padSmall
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Tokens.padSmall
                width: parent.width - 2 * x
                height: Tokens.toolHeight

                Row {
                    id: choices

                    // Only icons where the words would lie over Send.
                    readonly property bool narrow: bar.width < 620 * Tokens.scale

                    spacing: 2

                    IconButton {
                        id: attachButton

                        icon: "plus"
                        label: qsTr("Attach something (Ctrl+U)")
                        checked: root.popup === "attach"
                        onActivated: root.popup = root.popup === "attach" ? "" : "attach"
                    }
                    IconButton {
                        id: modelButton

                        icon: "layers"
                        enabled: !root.chat.locked
                        text: {
                            const name = root.chat.modelLabel || qsTr("Choose a model");
                            return name.length > 28 ? name.slice(0, 27) + "…" : name;
                        }
                        label: root.chat.locked ? qsTr("The preset answers with this model only") : qsTr("The model that answers")
                        checked: root.popup === "model"
                        onActivated: root.popup = root.popup === "model" ? "" : "model"
                    }
                    IconButton {
                        visible: root.backend.presets.length > 0
                        icon: "sliders"
                        text: choices.narrow ? "" : root.chat.presetName || qsTr("No preset")
                        label: qsTr("The instructions it follows")
                        checked: root.popup === "preset"
                        onActivated: root.popup = root.popup === "preset" ? "" : "preset"
                    }
                    IconButton {
                        icon: "theme"
                        label: qsTr("How it answers, and the window")
                        checked: root.popup === "more"
                        onActivated: root.popup = root.popup === "more" ? "" : "more"
                    }
                    IconButton {
                        id: projectButton

                        visible: root.backend.tools.projects.length > 0
                        icon: "folder"
                        text: choices.narrow ? "" : root.projectName(root.chat.project) || qsTr("No project")
                        label: qsTr("The project it belongs to")
                        checked: root.popup === "project"
                        onActivated: root.popup = root.popup === "project" ? "" : "project"
                    }
                    IconButton {
                        visible: root.backend.tools.on
                        enabled: !root.chat.toolsProblem
                        icon: "grid"
                        text: choices.narrow ? "" : root.usesTools ? qsTr("Tools") : qsTr("No tools")
                        label: root.chat.toolsProblem || qsTr("The tools this chat may use")
                        checked: root.popup === "tools"
                        onActivated: root.popup = root.popup === "tools" ? "" : "tools"
                    }
                }
                Text {
                    id: whereText

                    anchors.left: choices.right
                    anchors.leftMargin: Tokens.padSmall
                    anchors.right: micButton.visible ? micButton.left : sendButton.left
                    anchors.rightMargin: Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter
                    horizontalAlignment: Text.AlignRight
                    text: (root.chat.where || "") + (root.chat.where && (root.backend.profile.trim() !== "" || root.backend.remembered.trim() !== "" || (root.backend.memoryModel !== "" && root.backend.memory.trim() !== "")) ? qsTr(", with what is known about you") : "") + (root.chat.where && root.chat.notes ? qsTr(", with the project's notes") : "")
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                IconButton {
                    id: micButton

                    anchors.right: sendButton.left
                    anchors.rightMargin: 2
                    visible: Preferences.dictationEnabled
                    icon: root.backend.dictating ? "stop" : "microphone"
                    label: root.backend.dictating ? qsTr("Stop, and write down what was said (Ctrl+M)") : qsTr("Dictate (Ctrl+M)")
                    checked: root.backend.dictating
                    onActivated: root.backend.dictate(root.chatId)
                }
                IconButton {
                    id: sendButton

                    anchors.right: parent.right
                    primary: true
                    readonly property bool stops: root.chat.busy && composer.text.trim() === ""

                    icon: stops ? "stop" : "forward"
                    label: stops ? qsTr("Stop (Esc)") : (root.chat.busy ? qsTr("Send when the answer is there. Ctrl+Shift+Enter stops it and sends now") : (Preferences.aiSendKey === "control" ? qsTr("Send (Ctrl+Enter)") : qsTr("Send (Enter)")))
                    enabled: stops || composer.text.trim() !== ""
                    onActivated: stops ? root.backend.stop(root.chatId) : root.send()
                }
            }
        }

        DropArea {
            anchors.fill: parent
            onEntered: drag => drag.accepted = drag.hasUrls
            onDropped: drop => root.backend.attachUrls(root.chatId, drop.urls)
        }

        // The model or the preset is chosen here; a click elsewhere closes it.
        MouseArea {
            visible: root.popup !== ""
            anchors.fill: parent
            onClicked: root.popup = ""
        }
        ModelPicker {
            visible: root.popup === "model"
            anchors.bottom: composerBox.bottom
            anchors.bottomMargin: bar.height + 2 * Tokens.padSmall
            x: composerBox.x
            backend: root.backend
            current: root.chat.model ?? ""
            extra: [
                {
                    ref: "",
                    label: qsTr("As in Settings"),
                    where: root.backend.revision >= 0 ? root.backend.whereOf(Preferences.aiChatModel) : ""
                }
            ]
            onClosed: {
                root.popup = "";
                composer.forceActiveFocus();
            }
            onChosen: ref => {
                root.backend.setChatModel(root.chatId, ref);
                closed();
            }
        }
        SlashMenu {
            id: slash

            anchors.bottom: composerBox.top
            anchors.bottomMargin: Tokens.space
            x: composerBox.x
            backend: root.backend
            input: composer
            chatId: root.chatId
            locked: root.chat.locked === true
        }
        ChatTools {
            visible: root.popup === "tools"
            anchors.bottom: composerBox.bottom
            anchors.bottomMargin: bar.height + 2 * Tokens.padSmall
            anchors.right: composerBox.right
            backend: root.backend
            chatId: root.chatId
            chat: root.chat
        }
        ToolMentions {
            id: mentions

            anchors.bottom: composerBox.top
            anchors.bottomMargin: Tokens.space
            x: composerBox.x
            tools: root.backend.tools
            input: composer
        }
        Panel {
            visible: root.popup === "project"
            anchors.bottom: composerBox.bottom
            anchors.bottomMargin: bar.height + 2 * Tokens.padSmall
            x: composerBox.x + choices.x + projectButton.x

            Column {
                Repeater {
                    model: [
                        {
                            id: "",
                            name: qsTr("No project")
                        }
                    ].concat(root.backend.tools.projects)

                    IconButton {
                        required property var modelData

                        text: modelData.name
                        label: modelData.name
                        checked: (root.chat.project ?? "") === modelData.id
                        onActivated: {
                            root.backend.setChatProject(root.chatId, modelData.id);
                            root.popup = "";
                            composer.forceActiveFocus();
                        }
                    }
                }
            }
        }
        Panel {
            visible: root.popup === "preset"
            anchors.bottom: composerBox.bottom
            anchors.bottomMargin: bar.height + 2 * Tokens.padSmall
            x: composerBox.x + choices.x + modelButton.x + modelButton.width

            Column {
                Repeater {
                    model: [
                        {
                            id: "",
                            name: qsTr("No preset")
                        }
                    ].concat(root.backend.presets)

                    IconButton {
                        required property var modelData

                        icon: modelData.icon || "sliders"
                        text: modelData.name
                        label: modelData.name
                        checked: (root.chat.preset ?? "") === modelData.id
                        onActivated: {
                            root.backend.setChatPreset(root.chatId, modelData.id);
                            root.popup = "";
                            composer.forceActiveFocus();
                        }
                    }
                }
            }
        }
        AttachMenu {
            visible: root.popup === "attach"
            anchors.bottom: composerBox.bottom
            anchors.bottomMargin: bar.height + 2 * Tokens.padSmall
            x: composerBox.x
            backend: root.backend
            chatId: root.chatId
            onClosed: {
                root.popup = "";
                composer.forceActiveFocus();
            }
        }
        Panel {
            visible: root.popup === "more"
            anchors.bottom: composerBox.bottom
            anchors.bottomMargin: bar.height + 2 * Tokens.padSmall
            anchors.right: composerBox.right

            Column {
                spacing: Tokens.padSmall

                Text {
                    visible: effort.visible
                    text: qsTr("How long it thinks first")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                Segmented {
                    id: effort

                    readonly property var names: ({
                            none: qsTr("Not at all"),
                            low: qsTr("Short"),
                            medium: qsTr("Medium"),
                            high: root.chat.efforts?.length === 2 ? qsTr("Thinks") : qsTr("Long")
                        })

                    visible: (root.chat.efforts ?? []).length > 0
                    options: [
                        {
                            value: "",
                            label: qsTr("As usual")
                        }
                    ].concat((root.chat.efforts ?? []).map(value => ({
                                value: value,
                                label: names[value]
                            })))
                    current: root.chat.effort ?? ""
                    onChosen: value => root.backend.setEffort(root.chatId, value)
                }
                Text {
                    visible: root.chat.creative === true
                    text: qsTr("Creativity")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                Segmented {
                    visible: root.chat.creative === true
                    options: [
                        {
                            value: "",
                            label: qsTr("As usual")
                        },
                        {
                            value: "none",
                            label: qsTr("None")
                        },
                        {
                            value: "low",
                            label: qsTr("Low")
                        },
                        {
                            value: "medium",
                            label: qsTr("Medium")
                        },
                        {
                            value: "high",
                            label: qsTr("High")
                        }
                    ]
                    current: root.chat.creativity ?? ""
                    onChosen: value => root.backend.setCreativity(root.chatId, value)
                }
                TextButton {
                    enabled: root.chat.started === true && !root.chat.busy
                    text: qsTr("Summarise the earlier messages for the model")
                    onClicked: {
                        root.popup = "";
                        root.backend.summarise(root.chatId);
                    }
                }
                Row {
                    spacing: Tokens.padSmall

                    Toggle {
                        checked: Preferences.aiOnTop
                        label: qsTr("Keep this window over the others")
                        onToggled: value => root.stayAbove(value)
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Keep this window over the others")
                        color: Tokens.text
                        font.pointSize: Tokens.textHint
                    }
                }
            }
        }
    }

    // Where a dragged chat can go (AI-167). The folder button below the message box does the same.
    Panel {
        visible: root.dragging !== ""
        x: side.x + side.width + Tokens.padLarge
        y: side.y

        Column {
            spacing: 2

            Repeater {
                model: [
                    {
                        id: "",
                        name: qsTr("No project")
                    }
                ].concat(root.backend.tools.projects)

                Rectangle {
                    id: goal

                    required property var modelData

                    width: 260
                    height: 40
                    radius: Tokens.radiusControl
                    color: goalArea.containsDrag ? Tokens.selected : "transparent"

                    Icon {
                        id: goalIcon

                        x: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        name: goal.modelData.id === "" ? "close" : "folder"
                        color: Tokens.muted
                    }
                    Text {
                        anchors.left: goalIcon.right
                        anchors.leftMargin: Tokens.padSmall
                        anchors.right: parent.right
                        anchors.rightMargin: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        text: goal.modelData.name
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                    }
                    DropArea {
                        id: goalArea

                        anchors.fill: parent
                        keys: ["daylayer/chat"]
                        // Later: the list of chats, whose mouse this comes from, is read again.
                        onDropped: Qt.callLater(root.backend.setChatProject, root.dragging, goal.modelData.id)
                    }
                }
            }
        }
    }
    Rectangle {
        id: carried

        visible: root.dragging !== ""
        width: Math.min(220, carriedTitle.implicitWidth + 2 * Tokens.padSmall)
        height: 32
        radius: Tokens.radiusControl
        color: Tokens.elevated
        border.color: Tokens.border
        Drag.active: visible
        Drag.keys: ["daylayer/chat"]

        Text {
            id: carriedTitle

            x: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 2 * x
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Tokens.text
            font.pointSize: Tokens.textBody
        }
    }
}
