// SPDX-License-Identifier: GPL-3.0-or-later
// The user's AI commands, or with `kind` "preset" the presets for chats: a list, and a form to make
// or change one. Built-in commands can only be duplicated.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property AiBackend backend
    property string kind: "command"
    property var form: null // What is being edited: {id, model, output, icon}; null for none.
    property bool choosing: false
    property string problem
    readonly property bool commands: kind === "command"
    readonly property var entries: commands ? backend.commands : backend.presets

    function edit(entry, copy) {
        nameBox.text = copy ? qsTr("%1 copy").arg(entry.name) : entry.name;
        promptBox.text = entry.prompt;
        tagsBox.text = entry.tags ?? "";
        problem = "";
        choosing = false;
        form = {
            id: copy ? "" : entry.id,
            model: entry.model,
            output: entry.output ?? "show",
            icon: entry.icon ?? ""
        };
    }

    function change(values) {
        form = Object.assign({}, form, values);
    }

    function save() {
        problem = commands ? backend.saveCommand(form.id, nameBox.text, promptBox.text, form.model, form.output, form.icon, tagsBox.text) : backend.savePreset(form.id, nameBox.text, promptBox.text, form.model, form.icon, tagsBox.text);
        if (problem === "")
            form = null;
    }

    function modelName(ref) {
        return ref === "" ? qsTr("As above") : (backend.models.find(entry => entry.ref === ref)?.label ?? ref);
    }

    Column {
        width: parent.width
        spacing: Tokens.padSmall

        SettingRow {
            icon: card.commands ? "emoji" : "sliders"
            title: card.commands ? qsTr("AI commands") : qsTr("Presets")
            description: card.commands ? qsTr("Prompts to run on your text. Each is in the palette by its name and can have its own keys, under Commands above.") : qsTr("Instructions for a chat, such as “Answer as a strict editor”, and maybe a model. Start one from the palette or choose it in the chat window.")

            TextButton {
                icon: "plus"
                text: qsTr("New")
                label: card.commands ? qsTr("New AI command") : qsTr("New preset")
                onClicked: card.edit({
                    id: "",
                    name: "",
                    prompt: "",
                    model: ""
                }, false)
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
                id: promptBox

                width: parent.width
                implicitHeight: 120
                wraps: true
                label: card.commands ? qsTr("Prompt, such as: Translate {selection} into {argument name=\"language\"}") : qsTr("Instructions")
            }
            TextArea {
                id: tagsBox

                width: parent.width
                singleLine: true
                label: qsTr("Tags, words to find it by")
            }
            Row {
                spacing: 2
                Accessible.role: Accessible.Grouping
                Accessible.name: qsTr("Icon")

                Repeater {
                    model: ["emoji", "text", "pen", "check", "code", "quote", "bullets", "tasks", "heading", "link", "star", "info", "callout", "calculator", "note", "bell"]

                    IconButton {
                        required property string modelData

                        icon: modelData
                        label: qsTr("Icon: %1").arg(modelData)
                        checked: (card.form?.icon ?? "") === modelData
                        onActivated: card.change({
                            icon: checked ? "" : modelData
                        })
                    }
                }
            }
            Text {
                visible: card.commands
                width: parent.width
                wrapMode: Text.WordWrap
                text: qsTr("{selection} is the selected text, or the copied one when nothing is selected. {clipboard} is the copied text, {argument name=\"...\"} asks you first. {date} and the rest work as in snippets.")
                textFormat: Text.PlainText
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            SettingRow {
                icon: "layers"
                title: qsTr("Model")

                TextButton {
                    text: card.modelName(card.form?.model ?? "")
                    label: qsTr("Model: %1. Change it").arg(text)
                    onClicked: card.choosing = !card.choosing
                }
            }
            ModelPicker {
                visible: card.choosing
                width: parent.width
                backend: card.backend
                current: card.form?.model ?? ""
                extra: [
                    {
                        ref: "",
                        label: qsTr("As above, under Answer with"),
                        where: card.backend.revision >= 0 ? card.backend.whereOf("") : ""
                    }
                ]
                onClosed: card.choosing = false
                onChosen: ref => {
                    card.change({
                        model: ref
                    });
                    card.choosing = false;
                }
            }
            SettingRow {
                visible: card.commands
                icon: "clipboard"
                title: qsTr("The answer")
                description: (card.form?.output ?? "") === "type" ? qsTr("Shows first; Enter types it into the app you were in, where Daylayer's extension can. It is copied too.") : (card.form?.output === "copy" ? qsTr("Shows, and is copied when it is whole.") : qsTr("Shows; Enter copies it."))

                Segmented {
                    options: [
                        {
                            value: "show",
                            label: qsTr("Show")
                        },
                        {
                            value: "copy",
                            label: qsTr("Copy")
                        },
                        {
                            value: "type",
                            label: qsTr("Type in")
                        }
                    ]
                    current: card.form?.output ?? "show"
                    onChosen: value => card.change({
                            output: value
                        })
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
                    onClicked: card.save()
                }
                TextButton {
                    text: qsTr("Cancel")
                    onClicked: card.form = null
                }
            }
        }
        Repeater {
            model: card.entries

            Item {
                id: entry

                required property var modelData

                width: parent.width
                height: Tokens.toolHeight

                Text {
                    x: 34
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, buttons.x - x - Tokens.padSmall)
                    text: entry.modelData.name + (entry.modelData.own ? "" : qsTr("  ·  built in"))
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: entry.modelData.own ? Tokens.text : Tokens.muted
                    font.pointSize: Tokens.textBody
                }
                Row {
                    id: buttons

                    anchors.right: parent.right
                    spacing: 2

                    IconButton {
                        visible: entry.modelData.own
                        icon: "pen"
                        label: qsTr("Edit %1").arg(entry.modelData.name)
                        onActivated: card.edit(entry.modelData, false)
                    }
                    IconButton {
                        icon: "duplicate"
                        label: qsTr("Duplicate %1").arg(entry.modelData.name)
                        onActivated: card.edit(entry.modelData, true)
                    }
                    IconButton {
                        visible: entry.modelData.own
                        icon: "trash"
                        label: qsTr("Delete %1").arg(entry.modelData.name)
                        onActivated: card.backend.removeEntry(entry.modelData.id)
                    }
                }
            }
        }
    }
}
