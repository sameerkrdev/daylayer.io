// SPDX-License-Identifier: GPL-3.0-or-later
// The AI chat window (AI-045 to AI-049): the chats on the left, the open one on the right with
// its model and preset above and the box to write in below, which always says where the text goes.
// Enter sends, Shift+Enter starts a line, Ctrl+N a new chat, Ctrl+R answers again, Ctrl+F searches
// the chats, Escape stops an answer.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property AiBackend backend
    property string chatId
    property string popup: "" // "model" or "preset" while one is chosen.
    property bool renaming: false
    property bool deleting: false // The delete button was pressed once.
    property int editing: -1 // The message being edited.
    property string notice
    // Read again with each revision. The compiler drops a property that is read but not used.
    readonly property var chat: backend.revision >= 0 ? backend.chat(chatId) : ({})
    readonly property var chats: backend.revision >= 0 ? backend.findChats(search.text) : []

    function startNew() {
        chatId = backend.newChat("");
        composer.forceActiveFocus();
    }

    function send() {
        if (composer.text.trim() === "" || chat.busy)
            return;
        backend.send(chatId, composer.text, editing);
        editing = -1;
        composer.clear();
    }

    function edit(index, text) {
        editing = index;
        composer.text = text;
        composer.cursorPosition = composer.length;
        composer.forceActiveFocus();
    }

    // Stops the answer, or gives up editing.
    function stopOrGiveUp() {
        if (chat.busy) {
            backend.stop(chatId);
        } else if (editing >= 0) {
            editing = -1;
            composer.clear();
        }
        composer.forceActiveFocus();
    }

    function finishRenaming(save) {
        if (save)
            backend.rename(chatId, titleBox.text);
        renaming = false;
        composer.forceActiveFocus();
    }

    function remove() {
        if (!deleting) {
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
        editing = -1;
        composer.forceActiveFocus();
    }
    onActiveChanged: if (active && popup === "" && !renaming)
        composer.forceActiveFocus()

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
        sequence: "Ctrl+F"
        onActivated: search.forceActiveFocus()
    }
    Shortcut {
        sequence: "Ctrl+W"
        onActivated: root.close()
    }
    Shortcut {
        sequence: "Escape"
        enabled: root.popup === "" && !root.renaming
        onActivated: root.stopOrGiveUp()
    }
    Connections {
        function onMessage(text: string) {
            root.notice = text;
            noticeEnd.restart();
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
        ListView {
            id: chatList

            x: Tokens.padSmall
            anchors.top: searchBox.bottom
            anchors.topMargin: Tokens.padSmall
            anchors.bottom: parent.bottom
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
                Accessible.name: modelData.title
                Accessible.selected: shown
                Accessible.onPressAction: root.chatId = modelData.id
                Keys.onReturnPressed: root.chatId = modelData.id
                Keys.onSpacePressed: root.chatId = modelData.id

                Text {
                    x: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - 2 * x - (mark.visible ? 20 : 0)
                    text: entry.modelData.title
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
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
                    onClicked: root.chatId = entry.modelData.id
                }
            }
        }
        Text {
            visible: root.chats.length === 0
            anchors.centerIn: parent
            width: parent.width - 2 * Tokens.padLarge
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: search.text !== "" ? qsTr("No chat has these words") : (Preferences.aiHistory ? qsTr("Your chats are listed here") : qsTr("Chats are not saved. They go when Daylayer ends"))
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
                    icon: "clipboard"
                    label: qsTr("Copy the whole chat")
                    onActivated: root.backend.copyChat(root.chatId)
                }
                IconButton {
                    icon: "trash"
                    text: root.deleting ? qsTr("Delete?") : ""
                    label: root.deleting ? qsTr("Press again to delete the chat") : qsTr("Delete the chat")
                    iconColor: root.deleting ? Tokens.error : Tokens.text
                    onActivated: root.remove()
                }
            }
        }

        ChatView {
            id: view

            x: Tokens.padLarge
            anchors.top: head.bottom
            anchors.bottom: noticeText.visible ? noticeText.top : composerBox.top
            anchors.bottomMargin: Tokens.padSmall
            width: parent.width - 2 * x
            backend: root.backend
            chatId: root.chatId
            onEditWanted: (index, text) => root.edit(index, text)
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
                text: root.chat.modelLabel ? qsTr("Answers can be wrong. The AI cannot see or do anything on your computer; it gets only what you write here.") : qsTr("Turn AI answers on and choose a model in Daylayer's settings, AI answers.")
                color: Tokens.muted
                font.pointSize: Tokens.textBody
            }
        }

        Text {
            id: noticeText

            x: Tokens.padLarge
            anchors.bottom: composerBox.top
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

        Rectangle {
            id: composerBox

            x: Tokens.padLarge
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Tokens.padLarge
            width: parent.width - 2 * x
            height: writing.height + bar.height + 2 * Tokens.padSmall
            radius: Tokens.radiusTransient
            color: Tokens.canvas
            border.color: composer.activeFocus ? Tokens.focus : Tokens.border
            border.width: composer.activeFocus ? Tokens.focusWidth : 1

            Flickable {
                id: writing

                function follow(r) {
                    if (contentY >= r.y)
                        contentY = r.y;
                    else if (contentY + height <= r.y + r.height)
                        contentY = r.y + r.height - height;
                }

                x: Tokens.padLarge
                y: Tokens.padSmall + 2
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
                    KeyNavigation.tab: modelButton
                    onCursorRectangleChanged: writing.follow(cursorRectangle)
                    Keys.onEscapePressed: root.stopOrGiveUp() // The text box keeps it from the shortcut.
                    Keys.onPressed: event => {
                        if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !(event.modifiers & Qt.ShiftModifier)) {
                            root.send();
                            event.accepted = true;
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

                    spacing: 2

                    IconButton {
                        id: modelButton

                        icon: "layers"
                        text: root.chat.modelLabel || qsTr("Choose a model")
                        label: qsTr("The model that answers")
                        checked: root.popup === "model"
                        onActivated: root.popup = root.popup === "model" ? "" : "model"
                    }
                    IconButton {
                        visible: root.backend.presets.length > 0
                        icon: "sliders"
                        text: root.chat.presetName || qsTr("No preset")
                        label: qsTr("The instructions it follows")
                        checked: root.popup === "preset"
                        onActivated: root.popup = root.popup === "preset" ? "" : "preset"
                    }
                }
                Text {
                    id: whereText

                    anchors.left: choices.right
                    anchors.leftMargin: Tokens.padSmall
                    anchors.right: sendButton.left
                    anchors.rightMargin: Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter
                    horizontalAlignment: Text.AlignRight
                    text: (root.chat.where || "") + (root.chat.where && (root.backend.profile.trim() !== "" || root.backend.remembered.trim() !== "") ? qsTr(", with what you said about yourself") : "")
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                IconButton {
                    id: sendButton

                    anchors.right: parent.right
                    primary: true
                    icon: root.chat.busy ? "stop" : "forward"
                    label: root.chat.busy ? qsTr("Stop (Esc)") : qsTr("Send (Enter)")
                    enabled: root.chat.busy || composer.text.trim() !== ""
                    onActivated: root.chat.busy ? root.backend.stop(root.chatId) : root.send()
                }
            }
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
                    where: root.backend.revision >= 0 ? root.backend.whereOf("") : ""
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
        Panel {
            visible: root.popup === "preset"
            anchors.bottom: composerBox.bottom
            anchors.bottomMargin: bar.height + 2 * Tokens.padSmall
            x: composerBox.x + choices.x + modelButton.width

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
    }
}
