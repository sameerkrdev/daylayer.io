// SPDX-License-Identifier: GPL-3.0-or-later
// What a tool wants to do in a chat, for the user to allow or refuse (AI-113, ADR 0026). It shows
// every argument whole and as plain text, never takes the keyboard by itself, and its buttons
// wait a moment, so that a click or key meant for something else does not allow anything.
// A question of the model's (AI-193) shows here too; its answer allows nothing.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: card

    required property AiToolsBackend tools
    property string chatId
    property var question: null
    readonly property var kinds: ({
            reads: qsTr("It reads something."),
            changes: qsTr("It changes something on this computer."),
            sends: qsTr("It sends this out of this computer."),
            runs: qsTr("An outside program does this. Daylayer cannot check what it does.")
        })

    function load() {
        const next = tools.questions(chatId)[0] ?? null;
        if (next?.id === question?.id)
            return;
        question = next;
        own.text = "";
        whole.contentY = 0;
        if (next)
            ready.restart();
    }

    visible: question !== null
    height: visible ? texts.height + 2 * Tokens.padMedium : 0
    radius: Tokens.radiusTransient
    color: Tokens.surface
    border.color: Tokens.focus
    border.width: Tokens.focusWidth
    Accessible.role: Accessible.AlertMessage
    Accessible.name: question?.asks ? qsTr("The AI asks: %1").arg(question.effect) : question ? qsTr("The AI wants to use %1. %2").arg(question.tool).arg(question.effect) : ""
    onChatIdChanged: load()
    Component.onCompleted: load()

    Connections {
        function onQuestionsChanged() {
            card.load();
        }

        target: card.tools
    }
    Timer {
        id: ready

        interval: 700
    }

    Column {
        id: texts

        x: Tokens.padMedium
        y: Tokens.padMedium
        width: parent.width - 2 * x
        spacing: Tokens.padSmall

        Text {
            visible: card.question?.asks === true
            width: parent.width
            text: card.question?.asks ? card.question.effect : ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: Tokens.text
            font.pointSize: Tokens.textBody
            font.weight: Font.DemiBold
        }
        Text {
            visible: !card.question?.asks
            width: parent.width
            text: card.question ? (card.question.server === "" ? card.question.tool : qsTr("%1, from the server %2").arg(card.question.tool).arg(card.question.server)) : ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: Tokens.text
            font.pointSize: Tokens.textBody
            font.weight: Font.DemiBold
        }
        Text {
            width: parent.width
            text: card.question?.asks ? qsTr("Your answer goes to the model. It allows no tool anything.") : card.question ? card.question.effect + "\n" + card.kinds[card.question.kind] : ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        Rectangle {
            visible: values.text !== ""
            width: parent.width
            height: whole.height + 2 * Tokens.padSmall
            radius: Tokens.radiusControl
            color: Tokens.canvas
            border.color: Tokens.border

            Flickable {
                id: whole

                x: Tokens.padSmall
                y: Tokens.padSmall
                width: parent.width - 2 * x
                height: Math.min(180, values.height)
                contentHeight: values.height
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                ScrollThumb {}

                TextEdit {
                    id: values

                    width: whole.width
                    text: (card.question?.arguments ?? []).map(entry => entry.name + ": " + entry.value).join("\n")
                    textFormat: TextEdit.PlainText
                    readOnly: true
                    selectByMouse: true
                    wrapMode: TextEdit.Wrap
                    color: Tokens.text
                    selectionColor: Tokens.focus
                    selectedTextColor: Tokens.surface
                    font.family: "monospace"
                    font.pointSize: Tokens.textHint
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }
            }
        }
        Text {
            visible: whole.contentHeight > whole.height
            width: parent.width
            text: qsTr("There is more: scroll to see all of it, %1 characters.").arg(values.length)
            color: Tokens.error
            font.pointSize: Tokens.textHint
        }
        Flow {
            visible: card.question?.asks === true
            width: parent.width
            spacing: Tokens.space
            enabled: !ready.running

            Repeater {
                model: card.question?.options ?? []

                IconButton {
                    required property string modelData

                    text: modelData
                    label: qsTr("Answer: %1").arg(modelData)
                    bordered: true
                    onActivated: card.tools.reply(card.question.id, modelData)
                }
            }
        }
        Row {
            visible: card.question?.asks === true
            width: parent.width
            spacing: Tokens.padSmall
            enabled: !ready.running

            TextArea {
                id: own

                width: parent.width - answers.width - parent.spacing
                singleLine: true
                label: qsTr("Or write your own answer")
                onAccepted: answers.give()
            }
            Row {
                id: answers

                function give(): void {
                    if (own.text.trim() !== "" && enabled)
                        card.tools.reply(card.question.id, own.text);
                }

                spacing: Tokens.padSmall

                TextButton {
                    enabled: own.text.trim() !== ""
                    text: qsTr("Answer")
                    onClicked: answers.give()
                }
                TextButton {
                    text: qsTr("No answer")
                    onClicked: card.tools.reply(card.question.id, "")
                }
            }
        }
        Row {
            visible: !card.question?.asks
            spacing: Tokens.padSmall
            enabled: !ready.running

            TextButton {
                text: qsTr("Refuse")
                onClicked: card.tools.reply(card.question.id, "no")
            }
            TextButton {
                text: qsTr("Allow once")
                onClicked: card.tools.reply(card.question.id, "yes")
            }
            TextButton {
                visible: card.question?.canAlways === true
                text: qsTr("Always allow")
                label: qsTr("Always allow this tool, in chats that hold only what you wrote")
                onClicked: card.tools.reply(card.question.id, "always")
            }
        }
    }
}
