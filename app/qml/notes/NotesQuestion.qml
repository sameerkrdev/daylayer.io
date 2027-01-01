// SPDX-License-Identifier: GPL-3.0-or-later
// What the notes window has to know before it goes on (see Notes::question): a title, what it means,
// sometimes a line to type in, and the choices. Escape or a click beside it changes nothing.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

MouseArea {
    id: root

    required property var question // Empty for none.
    readonly property bool hasInput: question.input !== undefined
    readonly property var choices: question.choices ?? []
    signal answered(string id, string input)

    function handleKey(event): bool {
        if (event.key === Qt.Key_Escape) {
            answered("", "");
            return true;
        }
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            // Nothing that loses text happens by Enter alone.
            const first = choices.find(choice => !choice.danger);
            if (first)
                answered(first.id, input.text);
            return true;
        }
        return false;
    }

    visible: choices.length > 0
    onVisibleChanged: if (visible) {
        arrive.restart();
        input.text = question.input ?? "";
        if (hasInput)
            input.edit();
        else
            box.forceActiveFocus();
    }
    onQuestionChanged: if (visible && hasInput)
        input.text = question.input
    onPressed: answered("", "")

    Rectangle {
        anchors.fill: parent
        radius: Tokens.radiusTransient
        color: Tokens.shadow
    }
    Rectangle {
        id: box

        anchors.centerIn: parent
        width: Math.min(420, root.width - 2 * Tokens.padLarge)
        height: content.implicitHeight + 2 * Tokens.padLarge
        radius: Tokens.radiusCard
        color: Tokens.surface
        border.color: Tokens.border
        Accessible.role: Accessible.Dialog
        Accessible.name: root.question.title ?? ""
        Accessible.description: root.question.text ?? ""

        Shadow {}
        Arrive {
            id: arrive

            target: box
        }
        Keys.onPressed: event => {
            event.accepted = root.handleKey(event);
        }

        MouseArea {
            // Clicks on it are not beside it.
            anchors.fill: parent
        }
        Column {
            id: content

            x: Tokens.padLarge
            y: Tokens.padLarge
            width: parent.width - 2 * x
            spacing: Tokens.padMedium

            Text {
                width: parent.width
                text: root.question.title ?? ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Tokens.text
                font.pointSize: Tokens.textBody + 1.5
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Text {
                visible: text !== ""
                width: parent.width
                text: root.question.text ?? ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 6
                elide: Text.ElideRight
                color: Tokens.muted
                font.pointSize: Tokens.textBody
            }
            TextArea {
                id: input

                visible: root.hasInput
                width: parent.width
                singleLine: true
                label: root.question.title ?? ""
                onAccepted: root.answered(root.choices[0].id, text)
            }
            Flow {
                width: parent.width
                spacing: Tokens.padSmall

                Repeater {
                    model: root.choices

                    TextButton {
                        id: choice

                        required property var modelData

                        text: modelData.title
                        primary: !modelData.danger && modelData.id === root.choices.find(one => !one.danger)?.id
                        onClicked: root.answered(modelData.id, input.text)
                        Keys.onReturnPressed: root.answered(modelData.id, input.text)
                    }
                }
                TextButton {
                    text: qsTr("Cancel")
                    onClicked: root.answered("", "")
                    Keys.onReturnPressed: root.answered("", "")
                }
            }
        }
    }
}
