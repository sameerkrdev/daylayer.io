// SPDX-License-Identifier: GPL-3.0-or-later
// Projects (AI-134, AI-167, AI-168): chats that belong together, with instructions and files that go along with
// each message.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property AiBackend backend
    readonly property AiToolsBackend tools: backend.tools
    property var form: null // {id, files}
    property string problem

    function edit(project) {
        nameBox.text = project.name;
        textBox.text = project.instructions;
        problem = "";
        form = {
            id: project.id,
            files: Array.from(project.files) // A list of its own to change.
        };
    }

    function setFiles(files) {
        form = {
            id: form.id,
            files: files
        };
    }

    Connections {
        function onFileChosen(path: string) {
            if (card.form && !card.form.files.includes(path))
                card.setFiles(card.form.files.concat([path]));
        }

        target: card.tools
    }

    Column {
        width: parent.width
        spacing: Tokens.padSmall

        SettingRow {
            icon: "folder"
            title: qsTr("Projects")
            description: qsTr("Chats that belong together, with instructions and text files. All of it goes along with each message, to whoever answers. Choose the project in the chat window, drag a chat to it there, or start one in it from the palette.")

            TextButton {
                icon: "plus"
                text: qsTr("New")
                label: qsTr("New project")
                onClicked: card.edit({
                    id: "",
                    name: "",
                    instructions: "",
                    files: []
                })
            }
        }
        Column {
            visible: card.form !== null
            width: parent.width
            spacing: Tokens.padSmall

            TextArea {
                id: nameBox

                width: parent.width
                singleLine: true
                label: qsTr("Name")
            }
            TextArea {
                id: textBox

                width: parent.width
                implicitHeight: 100
                wraps: true
                label: qsTr("Instructions")
            }
            Repeater {
                model: card.form?.files ?? []

                SettingRow {
                    id: file

                    required property string modelData

                    icon: "note"
                    title: modelData

                    IconButton {
                        icon: "trash"
                        label: qsTr("Leave out %1").arg(file.modelData)
                        onActivated: card.setFiles(card.form.files.filter(path => path !== file.modelData))
                    }
                }
            }
            TextButton {
                icon: "plus"
                text: qsTr("Add a text file…")
                onClicked: card.tools.chooseProjectFile()
            }
            Loader {
                active: (card.form?.id ?? "") !== ""
                visible: active
                width: parent.width

                sourceComponent: AiMemory {
                    backend: card.backend
                    project: card.form?.id ?? ""
                }
            }
            Text {
                visible: card.problem !== ""
                text: card.problem
                color: Tokens.error
                font.pointSize: Tokens.textHint
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
            Row {
                spacing: Tokens.padSmall

                TextButton {
                    primary: true
                    text: qsTr("Save")
                    onClicked: {
                        card.problem = card.tools.saveProject(card.form.id, nameBox.text, textBox.text, card.form.files);
                        if (card.problem === "")
                            card.form = null;
                    }
                }
                TextButton {
                    text: qsTr("Cancel")
                    onClicked: card.form = null
                }
            }
        }
        Repeater {
            model: card.tools.projects

            SettingRow {
                id: entry

                required property var modelData

                title: modelData.name
                description: qsTr("%1 files").arg(modelData.files.length)

                Row {
                    spacing: 2

                    IconButton {
                        icon: "pen"
                        label: qsTr("Edit %1").arg(entry.modelData.name)
                        onActivated: card.edit(entry.modelData)
                    }
                    IconButton {
                        icon: "trash"
                        label: qsTr("Delete %1; its chats stay").arg(entry.modelData.name)
                        onActivated: card.tools.removeProject(entry.modelData.id)
                    }
                }
            }
        }
    }
}
