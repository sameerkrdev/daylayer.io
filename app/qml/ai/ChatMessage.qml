// SPDX-License-Identifier: GPL-3.0-or-later
// One message of an AI chat: the user's in a grey capsule on the right, the AI's as Markdown with
// its code in boxes of their own. What the AI wrote is shown through AiBackend.blocks(), which
// takes out pictures and HTML, so that nothing in it loads; a link opens only when clicked.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: message

    required property var backend // An AiBackend.
    property string role: "assistant"
    property string text
    property string model
    property string problem
    property bool busy: false // It is still arriving.
    property bool last: false
    property bool compact: false // In the palette: no buttons, and it never takes the keyboard.
    property bool open: false // All of a long message of the user's shows.
    readonly property bool mine: role === "user"
    readonly property var blocks: mine || text === "" ? [] : backend.blocks(text, Tokens.focus)
    signal editWanted
    signal regenerateWanted
    signal linkHovered(string link)

    spacing: Tokens.padSmall
    Accessible.role: Accessible.StaticText
    Accessible.name: (mine ? qsTr("You: %1") : qsTr("The AI: %1")).arg(text)

    HoverHandler {
        id: hover
    }

    Rectangle {
        visible: message.mine
        anchors.right: parent.right
        width: question.width + 2 * Tokens.padMedium
        height: questionColumn.height + 2 * Tokens.padSmall
        radius: Tokens.radiusTransient
        color: Tokens.selected

        Column {
            id: questionColumn

            x: Tokens.padMedium
            y: Tokens.padSmall

            Text {
                id: question

                width: Math.min(implicitWidth, message.width * 0.8)
                text: message.mine ? message.text : ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: message.open ? 100000 : 8
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
            TextButton {
                visible: question.truncated || message.open
                text: message.open ? qsTr("Show less") : qsTr("Show more")
                color: "transparent"
                activeFocusOnTab: !message.compact
                onClicked: message.open = !message.open
            }
        }
    }

    Repeater {
        model: message.blocks.length

        Item {
            id: block

            required property int index
            readonly property var piece: message.blocks[index] ?? ({})

            width: message.width
            height: piece.code ? codeBox.height : prose.height

            TextEdit {
                id: prose

                visible: !block.piece.code
                width: parent.width
                text: visible ? block.piece.html ?? "" : ""
                textFormat: TextEdit.RichText
                readOnly: true
                selectByMouse: true
                activeFocusOnPress: !message.compact
                wrapMode: TextEdit.Wrap
                color: Tokens.text
                selectionColor: Tokens.focus
                selectedTextColor: Tokens.surface
                font.pointSize: Tokens.textBody
                onLinkActivated: link => message.backend.openLink(link)
                onLinkHovered: link => message.linkHovered(link)
                Accessible.ignored: true

                HoverHandler {
                    cursorShape: prose.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor
                }
            }
            Rectangle {
                id: codeBox

                visible: block.piece.code === true
                width: parent.width
                height: codeHead.height + code.height + Tokens.padMedium
                radius: Tokens.radiusControl
                color: Tokens.canvas
                border.color: Tokens.border

                Item {
                    id: codeHead

                    width: parent.width
                    height: Tokens.toolHeight + Tokens.space

                    Text {
                        x: Tokens.padMedium
                        anchors.verticalCenter: parent.verticalCenter
                        text: block.piece.language || qsTr("Code")
                        textFormat: Text.PlainText
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                    IconButton {
                        anchors.right: parent.right
                        anchors.rightMargin: Tokens.space
                        anchors.verticalCenter: parent.verticalCenter
                        icon: "clipboard"
                        label: qsTr("Copy the code")
                        activeFocusOnTab: !message.compact
                        onActivated: message.backend.copy(block.piece.text)
                    }
                }
                TextEdit {
                    id: code

                    x: Tokens.padMedium
                    y: codeHead.height
                    width: parent.width - 2 * x
                    text: codeBox.visible ? block.piece.text : ""
                    textFormat: TextEdit.PlainText
                    readOnly: true
                    selectByMouse: true
                    activeFocusOnPress: !message.compact
                    wrapMode: TextEdit.Wrap
                    color: Tokens.text
                    selectionColor: Tokens.focus
                    selectedTextColor: Tokens.surface
                    font.family: "monospace"
                    font.pointSize: Tokens.textHint
                    Accessible.ignored: true
                }
            }
        }
    }

    Text {
        visible: message.busy && message.text === ""
        text: qsTr("Thinking…")
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }
    Text {
        visible: message.problem !== ""
        width: parent.width
        text: message.problem
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Tokens.error
        font.pointSize: Tokens.textHint
    }

    // What can be done with it, while the mouse is over it or a button has the keyboard.
    FocusScope {
        id: tools

        visible: !message.compact && !message.busy
        anchors.right: message.mine ? parent.right : undefined
        width: toolRow.width
        height: toolRow.height
        opacity: hover.hovered || activeFocus || (message.last && !message.mine) ? 1 : 0

        Row {
            id: toolRow

            spacing: 2

            IconButton {
                visible: message.text !== ""
                icon: "clipboard"
                label: qsTr("Copy")
                iconColor: Tokens.muted
                onActivated: message.backend.copy(message.text)
            }
            IconButton {
                visible: message.mine
                icon: "pen"
                label: qsTr("Edit and ask again")
                iconColor: Tokens.muted
                onActivated: message.editWanted()
            }
            IconButton {
                visible: message.mine
                icon: "star"
                label: qsTr("Remember this for every chat")
                iconColor: Tokens.muted
                onActivated: message.backend.remember(message.text)
            }
            IconButton {
                visible: message.last && !message.mine
                icon: "redo"
                label: qsTr("Answer again (Ctrl+R)")
                iconColor: Tokens.muted
                onActivated: message.regenerateWanted()
            }
            Text {
                visible: !message.mine && text !== ""
                anchors.verticalCenter: parent.verticalCenter
                leftPadding: Tokens.space
                text: message.model
                textFormat: Text.PlainText
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
        }
    }
}
