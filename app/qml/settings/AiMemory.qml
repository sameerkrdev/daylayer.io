// SPDX-License-Identifier: GPL-3.0-or-later
// Memory from chats (AI-095): off until the user chooses the model that makes it. What it noted
// shows here, to change or delete.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property AiBackend backend
    property bool choosing: false
    readonly property string model: backend.memoryModel

    Column {
        width: parent.width
        spacing: Tokens.padSmall

        SettingRow {
            icon: "star"
            title: qsTr("Learn from your chats")
            description: card.model === "" ? qsTr("Off. A model that you choose can look through what you wrote in chats and note lasting facts about you, which then go along with every question and chat.") : qsTr("Your own messages are read by the model below, without answers and attachments. A model on this computer does it once a day after an answer; any other only when you press Learn now.")

            Toggle {
                checked: card.model !== ""
                label: qsTr("Learn from your chats")
                onToggled: value => {
                    if (value)
                        card.choosing = true;
                    else
                        card.backend.memoryModel = "";
                }
            }
        }
        SettingRow {
            visible: card.model !== ""
            icon: "layers"
            title: qsTr("The model that reads them")
            description: card.backend.revision >= 0 ? card.backend.whereOf(card.model) : ""

            Row {
                spacing: Tokens.padSmall

                TextButton {
                    text: card.backend.models.find(entry => entry.ref === card.model)?.label ?? card.model
                    label: qsTr("Model: %1. Change it").arg(text)
                    onClicked: card.choosing = !card.choosing
                }
                TextButton {
                    enabled: !card.backend.learning
                    text: card.backend.learning ? qsTr("Reading…") : qsTr("Learn now")
                    onClicked: card.backend.learnNow()
                }
            }
        }
        ModelPicker {
            visible: card.choosing
            width: parent.width
            backend: card.backend
            current: card.model
            onClosed: card.choosing = false
            onChosen: ref => {
                card.backend.memoryModel = ref;
                card.choosing = false;
            }
        }
        TextArea {
            id: factsBox

            visible: card.model !== "" || text !== ""
            width: parent.width
            implicitHeight: 110
            wraps: true
            label: qsTr("Nothing noted yet")
            Component.onCompleted: text = card.backend.memory
            onEdited: text => card.backend.memory = text
        }
        TextButton {
            visible: factsBox.text !== ""
            text: qsTr("Forget all of it")
            onClicked: {
                factsBox.text = "";
                card.backend.memory = "";
            }
        }
    }
    Connections {
        function onLearningChanged() {
            if (!factsBox.editing)
                factsBox.text = card.backend.memory;
        }

        target: card.backend
    }
}
