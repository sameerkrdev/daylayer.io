// SPDX-License-Identifier: GPL-3.0-or-later
// Memory from chats (AI-095), or with `project` from that project's (AI-168): off until the user
// chooses the model that makes it. What it noted
// shows here, to change or delete.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: card

    required property AiBackend backend
    property string project: "" // A project's id.
    property bool choosing: false
    readonly property var row: project === "" ? null : backend.tools.projects.find(entry => entry.id === project) ?? null
    readonly property string model: project === "" ? backend.memoryModel : row?.memoryModel ?? ""
    readonly property string facts: project === "" ? backend.memory : row?.memory ?? ""
    readonly property string title: project === "" ? qsTr("Learn from your chats") : qsTr("Learn from this project's chats")
    readonly property string about: project === "" ? qsTr("Off. A model that you choose can look through what you wrote in chats and note lasting facts about you, which then go along with every question and chat.") : qsTr("Off. A model that you choose can look through what you wrote in this project's chats and note lasting facts about it, which then go along with each message in the project.")

    spacing: Tokens.padSmall
    onProjectChanged: factsBox.text = facts

    SettingRow {
        icon: "star"
        title: card.title
        description: card.model === "" ? card.about : qsTr("Your own messages are read by the model below, without answers and attachments. A model on this computer does it once a day after an answer; any other only when you press Learn now.")

        Toggle {
            checked: card.model !== ""
            label: card.title
            onToggled: value => {
                if (value)
                    card.choosing = true;
                else
                    card.backend.setLearner(card.project, "");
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
                onClicked: card.backend.learnNow(card.project)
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
            card.backend.setLearner(card.project, ref);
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
        Component.onCompleted: text = card.facts
        onEdited: text => card.backend.setFacts(card.project, text)
    }
    TextButton {
        visible: factsBox.text !== ""
        text: qsTr("Forget all of it")
        onClicked: {
            factsBox.text = "";
            card.backend.setFacts(card.project, "");
        }
    }
    Connections {
        function onLearningChanged() {
            if (!factsBox.editing)
                factsBox.text = card.facts;
        }

        target: card.backend
    }
}
