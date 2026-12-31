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
    property var steps: [] // What tools did for the answer (AI-116).
    property bool busy: false // It is still arriving.
    property bool last: false
    property bool compact: false // In the palette: no buttons, and it never takes the keyboard.
    property var attachments: []
    property real zoom: 1
    property bool marked: false // Found by a search.
    property bool summarising: false
    property bool open: false // All of a long message of the user's shows.
    property bool openSteps: false
    readonly property bool mine: role === "user"
    readonly property var blocks: mine || text === "" ? [] : backend.blocks(text, Tokens.focus)
    signal editWanted
    signal regenerateWanted
    signal branchWanted
    signal linkHovered(string link)

    spacing: Tokens.padSmall
    Accessible.role: Accessible.StaticText
    Accessible.name: (mine ? qsTr("You: %1") : qsTr("The AI: %1")).arg(text)

    HoverHandler {
        id: hover
    }

    AttachmentCards {
        visible: message.attachments.length > 0
        width: parent.width
        items: message.attachments
        compact: message.compact
    }
    Text {
        visible: message.marked && !message.mine
        text: qsTr("Found in this answer")
        color: Tokens.focus
        font.pointSize: Tokens.textHint
    }

    Rectangle {
        visible: message.mine
        anchors.right: parent.right
        width: question.width + 2 * Tokens.padMedium
        height: questionColumn.height + 2 * Tokens.padSmall
        radius: Tokens.radiusTransient
        color: Tokens.selected
        border.color: Tokens.focus
        border.width: message.marked ? Tokens.focusWidth : 0

        Column {
            id: questionColumn

            x: Tokens.padMedium
            y: Tokens.padSmall

            Text {
                id: question

                width: Math.min(implicitWidth, message.width * 0.65)
                text: message.mine ? message.text : ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: message.open ? 100000 : 8
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textBody * message.zoom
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

    // What tools did, a line each; more than three wait behind their number.
    Column {
        id: stepList

        readonly property bool folds: message.steps.length > 3 && !message.busy

        visible: message.steps.length > 0
        width: parent.width
        spacing: Tokens.space
        Accessible.role: Accessible.StaticText
        Accessible.name: qsTr("Tools used: %1").arg(message.steps.join(", "))

        TextButton {
            visible: stepList.folds
            text: message.openSteps ? qsTr("Hide the steps") : qsTr("Used tools (%1)").arg(message.steps.length)
            activeFocusOnTab: !message.compact
            onClicked: message.openSteps = !message.openSteps
        }
        Repeater {
            model: stepList.folds && !message.openSteps ? [] : message.steps

            Row {
                id: stepRow

                required property string modelData

                spacing: Tokens.padSmall

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 20
                    height: 20
                    radius: 5
                    color: Tokens.elevated

                    Icon {
                        anchors.centerIn: parent
                        width: 13
                        height: 13
                        name: "grid"
                        color: Tokens.muted
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, stepList.width - 20 - stepRow.spacing)
                    text: stepRow.modelData
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    maximumLineCount: message.openSteps ? 6 : 1
                    wrapMode: message.openSteps ? Text.Wrap : Text.NoWrap
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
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
                font.pointSize: Tokens.textBody * message.zoom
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
                        anchors.right: copyButton.left
                        anchors.verticalCenter: parent.verticalCenter
                        icon: "text"
                        label: Preferences.aiWrapCode ? qsTr("Do not wrap long lines") : qsTr("Wrap long lines")
                        checked: Preferences.aiWrapCode
                        activeFocusOnTab: !message.compact
                        onActivated: Preferences.aiWrapCode = !Preferences.aiWrapCode
                    }
                    IconButton {
                        id: copyButton

                        anchors.right: parent.right
                        anchors.rightMargin: Tokens.space
                        anchors.verticalCenter: parent.verticalCenter
                        icon: "clipboard"
                        label: qsTr("Copy the code")
                        activeFocusOnTab: !message.compact
                        onActivated: message.backend.copy(block.piece.text)
                    }
                }
                // Sideways only, for lines that do not wrap: a touchpad, or Shift and the wheel.
                Flickable {
                    id: codeView

                    x: Tokens.padMedium
                    y: codeHead.height
                    width: parent.width - 2 * x
                    height: code.height
                    contentWidth: code.width
                    contentHeight: height
                    flickableDirection: Flickable.HorizontalFlick
                    interactive: contentWidth > width
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true

                    WheelHandler {
                        acceptedModifiers: Qt.ShiftModifier
                        onWheel: event => codeView.contentX = Math.max(0, Math.min(codeView.contentWidth - codeView.width, codeView.contentX - event.angleDelta.y / 2))
                    }
                    TextEdit {
                        id: code

                        width: Preferences.aiWrapCode ? codeView.width : Math.max(codeView.width, implicitWidth)
                        text: codeBox.visible ? block.piece.text : ""
                        textFormat: TextEdit.PlainText
                        readOnly: true
                        selectByMouse: true
                        activeFocusOnPress: !message.compact
                        wrapMode: Preferences.aiWrapCode ? TextEdit.Wrap : TextEdit.NoWrap
                        color: Tokens.text
                        selectionColor: Tokens.focus
                        selectedTextColor: Tokens.surface
                        font.family: "monospace"
                        font.pointSize: Tokens.textHint * message.zoom
                        Accessible.ignored: true
                    }
                }
            }
        }
    }

    Text {
        visible: message.busy && message.text === ""
        width: parent.width
        wrapMode: Text.Wrap
        text: message.summarising ? qsTr("Summarising the earlier messages, as the chat is too long for the model…") : qsTr("Thinking…")
        color: Tokens.muted
        font.pointSize: Tokens.textBody * message.zoom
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
            UseInButton {
                height: Tokens.toolWidthSmall
                width: Tokens.toolWidthSmall
                compact: true
                path: message.text
                kind: message.text === "" ? "" : "text"
                without: "ai-text"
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
            IconButton {
                visible: !message.mine
                icon: "forward"
                label: qsTr("Go on from here in a new chat")
                iconColor: Tokens.muted
                onActivated: message.branchWanted()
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
