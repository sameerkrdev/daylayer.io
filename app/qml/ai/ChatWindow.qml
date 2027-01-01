// SPDX-License-Identifier: GPL-3.0-or-later
// The AI chat window (AI-045 to AI-049, AI-080 to AI-091, AI-160 to AI-175): the projects and chats
// on the left, the open one in the middle and its settings on the right, when they are wanted. Under
// the title it always says who answers and where the text goes. Enter sends (or Ctrl+Enter, by a
// setting), Shift+Enter starts a line, Ctrl+K lists what can be done with the chat, Ctrl+. opens its
// settings, Ctrl+N a new chat, Ctrl+R answers again, Ctrl+F searches in the chat and Ctrl+Shift+F
// the chats, Ctrl+1 to 9 opens one of the first chats, Ctrl+U attaches, Ctrl+M dictates, Ctrl+Shift+D
// marks the chat as unread, Ctrl++ and Ctrl+- change the size of the text, Escape stops an answer.
// The companion finds this window by the end of its title.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property AiBackend backend
    property string chatId
    property string popup: "" // "model" or "attach" while it is open.
    property bool configuring: false // The chat's settings show.
    property string project: "" // Only the chats of this project are listed.
    property bool renaming: false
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

    // Enter. While an answer runs the message waits for it, or stops it: as the setting says, and the
    // other way with `other`.
    function submit(other) {
        if (chat.busy && (Preferences.aiFollowUp === "steer") !== other)
            steer();
        else
            send();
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
        } else if (Preferences.settingsEscapeCloses && composer.text === "") {
            close();
            return;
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

    // What can be done with a chat of the list; the open one's own come first.
    function openMenu(id, x, y) {
        const about = backend.chat(id);
        const open = id === chatId;
        const action = (name, title, icon, keys, section, confirm) => ({
                    id: name,
                    title: title,
                    icon: icon,
                    keys: open ? keys : "",
                    section: section,
                    confirm: confirm === true
                });
        const kept = about.started === true && !about.deleted;
        menu.chat = id;
        menu.open([].concat(open && kept && !about.busy ? [action("again", qsTr("Answer again"), "redo", "Ctrl+R", "answer")] : [], open && about.started ? [action("find", qsTr("Find in this chat"), "search", "Ctrl+F", "answer")] : [], open ? [action("model", qsTr("Change the model"), "layers", "", "answer"), action("settings", qsTr("Chat settings"), "sliders", "Ctrl+.", "answer")] : [], kept ? [action("pin", about.pinned ? qsTr("Unpin") : qsTr("Pin"), "star", "", "chat"), action("rename", qsTr("Rename"), "pen", "", "chat")] : [], kept && !about.busy ? [action("unread", qsTr("Mark as unread"), "bell", "Ctrl+Shift+D", "chat")] : [], about.started ? [action("copy", qsTr("Copy the whole chat"), "clipboard", "", "chat")] : [], kept ? [action("archive", about.archived ? qsTr("Take out of the archive") : qsTr("Archive"), "folder", "", "chat"), action("delete", qsTr("Delete"), "trash", "", "delete", true)] : [], about.deleted ? [action("restore", qsTr("Restore"), "undo", "", "delete"), action("delete", qsTr("Delete for good"), "trash", "", "delete", true)] : [], open ? [action("new", qsTr("New chat"), "plus", "Ctrl+N", "new")] : []), about.title ?? "");
        menu.x = Math.max(Tokens.padSmall, Math.min(width - menu.width - Tokens.padSmall, x));
        menu.y = Qt.binding(() => Math.max(Tokens.padSmall, Math.min(height - menu.height - Tokens.padSmall, y)));
        menuKeys.forceActiveFocus();
    }

    function openOwnMenu() {
        popup = "";
        openMenu(chatId, width - Tokens.padSmall, 48);
    }

    function runMenu(name) {
        const id = menu.chat;
        menu.visible = false;
        composer.forceActiveFocus();
        ({
                again: () => backend.regenerate(id),
                find: () => find(),
                model: () => changeModel(),
                settings: () => configuring = true,
                pin: () => backend.setPinned(id, !backend.chat(id).pinned),
                rename: () => {
                    chatId = id;
                    titleBox.text = chat.title;
                    renaming = true;
                    titleBox.edit();
                },
                unread: () => id === chatId ? markUnread() : backend.markUnread(id),
                copy: () => backend.copyChat(id),
                archive: () => backend.setArchived(id, !backend.chat(id).archived),
                restore: () => backend.restoreChat(id),
                // Once, it goes to the recently deleted ones; from there for good, which is asked.
                delete: () => backend.chat(id).deleted ? sure.chat = id : remove(id),
                new: () => startNew()
            })[name]();
    }

    function remove(id) {
        backend.removeChat(id);
        if (id === chatId)
            startNew();
    }

    function changeModel() {
        if (chat.locked) {
            notice = qsTr("The preset answers with this model only");
            noticeEnd.restart();
        } else {
            popup = popup === "model" ? "" : "model";
        }
    }

    function find() {
        finding = true;
        findBox.forceActiveFocus();
        findBox.selectAll();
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
        if (popup === "" && !renaming && !finding && !menu.visible)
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
        onActivated: root.find()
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
        sequence: "Ctrl+K"
        onActivated: menu.visible ? menuKeys.leave() : root.openOwnMenu()
    }
    Shortcut {
        sequence: "Ctrl+."
        onActivated: root.configuring = !root.configuring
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

    component SideHeading: Text {
        width: parent?.width ?? 0
        height: 28
        leftPadding: Tokens.padSmall
        bottomPadding: Tokens.space
        verticalAlignment: Text.AlignBottom
        textFormat: Text.PlainText
        elide: Text.ElideRight
        color: Tokens.muted
        font.pointSize: Tokens.textHint
        font.weight: Font.Medium
        Accessible.role: Accessible.Heading
        Accessible.name: text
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
        ListView {
            id: chatList

            x: Tokens.padSmall
            anchors.top: searchBox.bottom
            anchors.topMargin: Tokens.padSmall
            anchors.bottom: shelves.top
            anchors.bottomMargin: Tokens.padSmall
            width: parent.width - 2 * x
            clip: true
            spacing: 2
            model: root.chats
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            Accessible.role: Accessible.List
            Accessible.name: qsTr("Chats")

            // A project shows its own chats while it is chosen; again shows all.
            header: Column {
                width: ListView.view.width
                spacing: 2
                visible: root.backend.tools.projects.length > 0 && root.shelf === "" && search.text === ""
                height: visible ? implicitHeight : 0

                SideHeading {
                    text: qsTr("Projects")
                }
                Repeater {
                    model: root.backend.tools.projects

                    Rectangle {
                        id: projectRow

                        required property var modelData
                        readonly property bool shown: modelData.id === root.project

                        function toggle(): void {
                            root.project = shown ? "" : modelData.id;
                        }

                        width: parent.width
                        height: 32
                        radius: Tokens.radiusControl
                        color: shown ? Tokens.selected : (projectMouse.containsMouse ? Tokens.elevated : "transparent")
                        border.color: Tokens.focus
                        border.width: activeFocus ? Tokens.focusWidth : 0
                        activeFocusOnTab: true
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("The project %1").arg(modelData.name)
                        Accessible.checkable: true
                        Accessible.checked: shown
                        Accessible.onPressAction: toggle()
                        Keys.onReturnPressed: toggle()
                        Keys.onSpacePressed: toggle()

                        Icon {
                            id: projectIcon

                            x: Tokens.padSmall
                            anchors.verticalCenter: parent.verticalCenter
                            width: 16
                            height: 16
                            name: "folder"
                            color: Tokens.muted
                        }
                        Text {
                            anchors.left: projectIcon.right
                            anchors.leftMargin: Tokens.padSmall
                            anchors.right: parent.right
                            anchors.rightMargin: Tokens.padSmall
                            anchors.verticalCenter: parent.verticalCenter
                            text: projectRow.modelData.name
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: Tokens.text
                            font.pointSize: Tokens.textBody
                        }
                        MouseArea {
                            id: projectMouse

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: projectRow.toggle()
                        }
                    }
                }
            }
            section.property: "section"
            section.delegate: SideHeading {
                required property string section

                width: ListView.view.width
                text: section
            }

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
                Keys.onMenuPressed: showMenu(x + width / 2, height)

                function showMenu(x: real, y: real): void {
                    const at = mapToItem(null, x, y);
                    root.openMenu(modelData.id, at.x, at.y);
                }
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

                    visible: entry.modelData.busy
                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    width: 14
                    height: 14
                    name: "timer"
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
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: mouse => {
                        if (mouse.button === Qt.RightButton)
                            entry.showMenu(mouse.x, mouse.y);
                        else
                            root.chatId = entry.modelData.id;
                    }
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
        width: parent.width - x - (root.configuring && settings.beside ? settings.width : 0)
        height: parent.height

        // The title and what can be done with the chat.
        Item {
            id: head

            x: Tokens.padLarge
            width: parent.width - 2 * x
            height: 52

            Column {
                visible: !root.renaming
                anchors.verticalCenter: parent.verticalCenter
                width: headButtons.x - Tokens.padMedium

                Text {
                    width: parent.width
                    text: root.chat.title || qsTr("New chat")
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: Font.DemiBold
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
                // Who answers, and where the text goes.
                Text {
                    id: whereText

                    readonly property string where: (root.chat.where || "") + (root.chat.where && (root.backend.profile.trim() !== "" || root.backend.remembered.trim() !== "" || (root.backend.memoryModel !== "" && root.backend.memory.trim() !== "")) ? qsTr(", with what is known about you") : "") + (root.chat.where && root.chat.notes ? qsTr(", with the project's notes") : "")

                    width: Math.min(implicitWidth, parent.width)
                    text: root.chat.modelLabel ? root.chat.modelLabel + "  ·  " + where : qsTr("Choose a model")
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: whereMouse.containsMouse ? Tokens.text : Tokens.muted
                    font.pointSize: Tokens.textHint
                    Accessible.role: Accessible.Button
                    Accessible.name: root.chat.locked ? text : qsTr("%1. Changes the model").arg(text)
                    Accessible.onPressAction: root.changeModel()

                    MouseArea {
                        id: whereMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.changeModel()
                    }
                }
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

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                IconButton {
                    icon: "bullets"
                    label: qsTr("What can be done with the chat (Ctrl+K)")
                    checked: menu.visible && menu.chat === root.chatId
                    onActivated: root.openOwnMenu()
                }
                IconButton {
                    icon: "sliders"
                    label: qsTr("Chat settings (Ctrl+.)")
                    checked: root.configuring
                    onActivated: root.configuring = !root.configuring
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
            height: writing.y + writing.height + Tokens.padMedium + (chips.visible ? chips.height + Tokens.padSmall : 0)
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

                x: attachButton.x + attachButton.width + Tokens.space
                y: Tokens.padMedium + (attached.visible ? attached.height + Tokens.space : 0)
                width: (micButton.visible ? micButton.x : sendButton.x) - x - Tokens.padSmall
                height: Math.min(180, Math.max(22, composer.contentHeight))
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
                    activeFocusOnTab: true
                    Accessible.role: Accessible.EditableText
                    Accessible.name: qsTr("Write a message")
                    Accessible.description: whereText.text
                    KeyNavigation.priority: KeyNavigation.BeforeItem
                    Keys.forwardTo: [emojiMenu]
                    KeyNavigation.tab: mentions.open || slash.open || emojiMenu.visible ? null : micButton
                    onCursorRectangleChanged: writing.follow(cursorRectangle)
                    // The text box keeps it from the shortcut.
                    Keys.onEscapePressed: event => {
                        if (!mentions.handleKey(event) && !slash.handleKey(event))
                            root.stopOrGiveUp();
                    }
                    Keys.onPressed: event => {
                        const control = (event.modifiers & Qt.ControlModifier) !== 0;
                        if (mentions.handleKey(event) || slash.handleKey(event)) {
                            event.accepted = true;
                            return;
                        }
                        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                            const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
                            const byControl = Preferences.aiSendKey === "control";
                            event.accepted = control || !(byControl || shift);
                            if (event.accepted)
                                root.submit(byControl ? shift : control);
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
            IconButton {
                id: attachButton

                x: Tokens.padSmall
                anchors.verticalCenter: sendButton.verticalCenter
                icon: "plus"
                label: qsTr("Attach something (Ctrl+U)")
                checked: root.popup === "attach"
                onActivated: root.popup = root.popup === "attach" ? "" : "attach"
            }
            IconButton {
                id: micButton

                anchors.right: sendButton.left
                anchors.rightMargin: 2
                anchors.verticalCenter: sendButton.verticalCenter
                visible: Preferences.dictationEnabled
                icon: root.backend.dictating ? "stop" : "microphone"
                label: root.backend.dictating ? qsTr("Stop, and write down what was said (Ctrl+M)") : qsTr("Dictate (Ctrl+M)")
                checked: root.backend.dictating
                onActivated: root.backend.dictate(root.chatId)
            }
            IconButton {
                id: sendButton

                readonly property bool stops: root.chat.busy === true && composer.text.trim() === ""

                anchors.right: parent.right
                anchors.rightMargin: Tokens.padSmall
                // Beside the last line.
                y: writing.y + writing.height - 11 - height / 2
                primary: true
                icon: stops ? "stop" : "forward"
                label: stops ? qsTr("Stop (Esc)") : (root.chat.busy ? (Preferences.aiFollowUp === "steer" ? qsTr("Stop the answer and send now") : qsTr("Send when the answer is there")) : (Preferences.aiSendKey === "control" ? qsTr("Send (Ctrl+Enter)") : qsTr("Send (Enter)")))
                enabled: stops || composer.text.trim() !== ""
                onActivated: stops ? root.backend.stop(root.chatId) : root.submit(false)
            }
            // What is set for the chat, and only that.
            Row {
                id: chips

                visible: chipList.count > 0
                x: Tokens.padSmall
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Tokens.padSmall
                width: parent.width - 2 * x
                clip: true
                spacing: Tokens.space

                Repeater {
                    id: chipList

                    model: [
                        {
                            icon: "sliders",
                            text: root.chat.presetName ?? ""
                        },
                        {
                            icon: "folder",
                            text: root.projectName(root.chat.project)
                        },
                        {
                            icon: "timer",
                            text: root.chat.effort ? qsTr("Thinking set") : ""
                        },
                        {
                            icon: "theme",
                            text: root.chat.creativity ? qsTr("Creativity set") : ""
                        },
                        {
                            icon: "grid",
                            text: !root.backend.tools.on || root.chat.toolsProblem ? "" : (root.chat.tools !== true ? qsTr("No tools") : (root.chat.toolsOff ?? []).length > 0 ? qsTr("Fewer tools") : "")
                        }
                    ].filter(chip => chip.text !== "")

                    IconButton {
                        required property var modelData

                        height: 26
                        icon: modelData.icon
                        text: modelData.text
                        label: qsTr("%1: opens the chat settings").arg(modelData.text)
                        bordered: true
                        onActivated: root.configuring = true
                    }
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
            anchors.top: head.bottom
            height: Math.min(420, composerBox.y - head.height)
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
        EmojiMenu {
            id: emojiMenu

            input: composer
        }
        ToolMentions {
            id: mentions

            anchors.bottom: composerBox.top
            anchors.bottomMargin: Tokens.space
            x: composerBox.x
            tools: root.backend.tools
            input: composer
        }
        AttachMenu {
            visible: root.popup === "attach"
            anchors.bottom: composerBox.top
            anchors.bottomMargin: Tokens.space
            x: composerBox.x
            backend: root.backend
            chatId: root.chatId
            onClosed: {
                root.popup = "";
                composer.forceActiveFocus();
            }
        }
    }
    ChatSettings {
        id: settings

        // Where the chat would get too narrow it lies over it.
        readonly property bool beside: root.width - side.width - width > 420

        visible: root.configuring
        anchors.right: parent.right
        width: Math.min(340, Math.round(root.width * 0.36))
        height: parent.height
        backend: root.backend
        chatId: root.chatId
        chat: root.chat
        onAboveChosen: above => root.stayAbove(above)
        onClosed: {
            root.configuring = false;
            composer.forceActiveFocus();
        }
    }

    // The actions of a chat; a click elsewhere closes them.
    MouseArea {
        visible: menu.visible
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        z: 2
        onClicked: menuKeys.leave()
    }
    Item {
        id: menuKeys

        function leave(): void {
            menu.visible = false;
            composer.forceActiveFocus();
        }

        // Plain keys are the menu's while it is open; those with Ctrl are the window's.
        Keys.onShortcutOverride: event => event.accepted = menu.visible && !(event.modifiers & Qt.ControlModifier)
        Keys.onPressed: event => {
            event.accepted = menu.visible && menu.handleKey(event, "");
            if (!menu.visible)
                composer.forceActiveFocus();
        }
    }
    PaletteActions {
        id: menu

        property string chat

        z: 3
        ownKeys: true
        transformOrigin: Item.TopLeft
        mostHeight: root.height - 2 * Tokens.padLarge
        onChosen: index => root.runMenu(actions[index].id)
    }
    Loader {
        id: sure

        property string chat: ""

        active: chat !== ""
        sourceComponent: Sheet {
            title: qsTr("Delete the chat for good?")
            cardWidth: 420
            onClosed: sure.chat = ""

            Column {
                width: parent.width
                spacing: Tokens.padLarge

                Text {
                    width: parent.width
                    text: qsTr("“%1” cannot be brought back after this.").arg(root.backend.chat(sure.chat).title ?? "")
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                }
                Row {
                    anchors.right: parent.right
                    spacing: Tokens.padSmall

                    TextButton {
                        text: qsTr("Cancel")
                        onClicked: sure.chat = ""
                    }
                    TextButton {
                        text: qsTr("Delete for good")
                        primary: true
                        onClicked: {
                            const id = sure.chat;
                            sure.chat = "";
                            root.remove(id);
                        }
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
