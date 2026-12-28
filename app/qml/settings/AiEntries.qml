// SPDX-License-Identifier: GPL-3.0-or-later
// The user's AI commands, or with `kind` "preset" the presets for chats: a table with the alias
// and hotkey of each, and a dialog to make or change one. Built-in ones can only be duplicated.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property AiBackend backend
    required property SettingsBackend settings
    property string kind: "command"
    // What is being edited: {id, model, output, icon, effort, creativity, locked}; null for none.
    property var form: null
    property bool choosing: false
    property string problem
    property string tag: "" // Only those that have it are listed.
    property bool library: false // The ready-made presets show.
    property var known: [] // The palette's commands, with their aliases and hotkeys.
    readonly property bool commands: kind === "command"
    readonly property string heading: commands ? qsTr("AI commands") : qsTr("Presets")
    readonly property string prefix: commands ? "page.ai." : "ai.preset." // As in ai_rows.cpp.
    readonly property var entries: commands ? backend.commands : backend.presets
    readonly property var tags: Array.from(new Set(tagsOf(entries.map(entry => entry.tags).join(" ")))).sort()
    readonly property string defaultModel: commands ? Preferences.aiCommandModel : Preferences.aiChatModel
    readonly property var levels: [
        {
            value: "",
            label: qsTr("As usual")
        },
        {
            value: "none",
            label: qsTr("None")
        },
        {
            value: "low",
            label: qsTr("Low")
        },
        {
            value: "medium",
            label: qsTr("Medium")
        },
        {
            value: "high",
            label: qsTr("High")
        }
    ]
    readonly property var placeholders: [
        {
            text: "{selection}",
            label: qsTr("The selected text, or the copied one when nothing is selected")
        },
        {
            text: "{clipboard}",
            label: qsTr("The copied text")
        },
        {
            text: "{argument name=\"language\"}",
            label: qsTr("Something you are asked first")
        },
        {
            text: "{date}",
            label: qsTr("The date of today")
        }
    ]

    function tagsOf(words) {
        return words.toLowerCase().split(/[\s,]+/).filter(word => word !== "");
    }

    function refresh() {
        known = settings.commandsOf("ai");
    }

    // Each entry as the table has it. The palette lists none while nothing can answer.
    function rows() {
        const wanted = tagRow.current === "" ? entries : entries.filter(entry => tagsOf(entry.tags).includes(tagRow.current));
        return wanted.map(entry => {
            const id = prefix + entry.id;
            const found = known.find(command => command.id === id);
            return {
                id: id,
                title: entry.name,
                icon: "icon:" + (entry.icon || (commands ? "text" : "sliders")),
                alias: found?.alias ?? "",
                keys: found?.keys ?? "",
                enabled: found?.enabled ?? true
            };
        });
    }

    function edit(entry, copy) {
        problem = "";
        choosing = false;
        form = {
            id: copy ? "" : entry.id,
            model: entry.model,
            output: entry.output ?? "show",
            icon: entry.icon ?? "",
            effort: entry.effort ?? "",
            creativity: entry.creativity ?? "",
            locked: entry.locked ?? false
        };
        nameBox.text = copy ? qsTr("%1 copy").arg(entry.name) : entry.name;
        promptBox.text = entry.prompt;
        tagsBox.text = entry.tags ?? "";
        nameBox.startEditing();
    }

    function change(values) {
        form = Object.assign({}, form, values);
    }

    function save() {
        const entry = Object.assign({}, form, {
            name: nameBox.text,
            prompt: promptBox.text,
            tags: tagsBox.text
        });
        problem = commands ? backend.saveCommand(entry) : backend.savePreset(entry);
        if (problem === "")
            form = null;
    }

    function modelName(ref) {
        return ref === "" ? qsTr("The default") : (backend.models.find(entry => entry.ref === ref)?.label ?? ref);
    }

    spacing: Tokens.padMedium
    Component.onCompleted: refresh()

    Connections {
        function onChanged() {
            later.restart();
        }

        target: page.backend
    }
    Timer {
        id: later

        interval: 1200 // The palette lists its commands a moment later.
        onTriggered: page.refresh()
    }

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            SettingRow {
                title: page.heading // Not a text here: the search would list it for both pages.
                description: page.commands ? qsTr("Prompts to run on your text. Each is in the palette by its name, with an alias and a hotkey if you give it some.") : qsTr("Instructions for a chat, such as “Answer as a strict editor”, and maybe a model. Start one from the palette or choose it in the chat window.")

                Row {
                    spacing: Tokens.padSmall

                    TextButton {
                        visible: !page.commands
                        text: page.library ? qsTr("Hide ready-made") : qsTr("Ready-made")
                        label: page.library ? qsTr("Hide the ready-made presets") : qsTr("Show ready-made presets to add")
                        onClicked: page.library = !page.library
                    }
                    TextButton {
                        icon: "plus"
                        text: qsTr("New")
                        label: page.commands ? qsTr("New AI command") : qsTr("New preset")
                        onClicked: page.edit({
                            id: "",
                            name: "",
                            prompt: "",
                            model: ""
                        }, false)
                    }
                }
            }
            SettingRow {
                title: qsTr("Import and export")
                description: qsTr("Your own AI commands and presets together, as a JSON file in Downloads. Models are left out, so a file from elsewhere cannot choose where your text goes.")

                Row {
                    spacing: Tokens.padSmall

                    TextButton {
                        text: qsTr("Import...")
                        onClicked: page.backend.importEntries()
                    }
                    TextButton {
                        text: qsTr("Export")
                        onClicked: page.backend.exportEntries()
                    }
                }
            }
            AiNotice {
                source: page.backend
            }
            Repeater {
                model: page.library ? page.backend.presetLibrary() : []

                SettingRow {
                    id: ready

                    required property var modelData
                    readonly property bool added: page.entries.some(entry => entry.name === modelData.name)

                    title: modelData.name
                    description: modelData.prompt

                    TextButton {
                        enabled: !ready.added
                        text: ready.added ? qsTr("Added") : qsTr("Add")
                        label: qsTr("Add %1 to your presets").arg(ready.modelData.name)
                        onClicked: page.backend.savePreset(ready.modelData)
                    }
                }
            }
        }
    }
    Segmented {
        id: tagRow

        // A tag that is gone lists everything.
        current: page.tags.includes(page.tag) ? page.tag : ""
        visible: page.tags.length > 0
        wrapWidth: parent.width
        options: [
            {
                value: "",
                label: qsTr("All")
            }
        ].concat(page.tags.map(tag => ({
                    value: tag,
                    label: tag
                })))
        onChosen: value => page.tag = value
    }
    CommandTable {
        visible: commands.length > 0
        width: parent.width
        backend: page.settings
        titled: true
        commands: page.rows()
        options: page.entries.reduce((all, entry) => Object.assign(all, {
                [page.prefix + entry.id]: entryButtons
            }), {})
        onChanged: page.refresh()
    }
    Component {
        id: entryButtons

        Row {
            id: buttons

            property string commandId
            readonly property var entry: page.entries.find(one => page.prefix + one.id === commandId) ?? null

            spacing: Tokens.padSmall
            bottomPadding: Tokens.padSmall

            TextButton {
                visible: buttons.entry?.own === true
                icon: "pen"
                text: qsTr("Edit…")
                label: qsTr("Edit %1").arg(buttons.entry?.name ?? "")
                onClicked: page.edit(buttons.entry, false)
            }
            TextButton {
                icon: "duplicate"
                text: qsTr("Duplicate…")
                label: qsTr("Duplicate %1").arg(buttons.entry?.name ?? "")
                onClicked: page.edit(buttons.entry, true)
            }
            TextButton {
                visible: buttons.entry?.own === true
                icon: "trash"
                text: qsTr("Delete")
                label: qsTr("Delete %1").arg(buttons.entry?.name ?? "")
                onClicked: page.backend.removeEntry(buttons.entry.id)
            }
            Text {
                visible: buttons.entry?.own === false
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Built in: duplicate it to change it")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
        }
    }

    Sheet {
        parent: page.Window.contentItem ?? null // Out of the page, which scrolls.
        visible: page.form !== null
        title: page.commands ? (page.form?.id ? qsTr("Edit AI command") : qsTr("New AI command")) : (page.form?.id ? qsTr("Edit preset") : qsTr("New preset"))
        icon: page.commands ? "text" : "sliders"
        cardWidth: 860
        onClosed: page.form = null
        onSubmitted: page.save()

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            // What it says at the left, how it runs at the right.
            Row {
                width: parent.width
                spacing: Tokens.padLarge

                Column {
                    width: (parent.width - parent.spacing) * 0.55
                    spacing: Tokens.padSmall

                    TextArea {
                        id: nameBox

                        emoji: true
                        width: parent.width
                        singleLine: true
                        tabMoves: true
                        label: qsTr("Name")
                    }
                    TextArea {
                        id: promptBox

                        emoji: true
                        width: parent.width
                        implicitHeight: 240
                        wraps: true
                        tabMoves: true
                        label: page.commands ? qsTr("Prompt, such as: Translate {selection} into {argument name=\"language\"}") : qsTr("Instructions")
                    }
                    Flow {
                        visible: page.commands
                        width: parent.width
                        spacing: Tokens.space

                        Repeater {
                            model: page.placeholders

                            IconButton {
                                required property var modelData

                                height: 26
                                icon: "plus"
                                text: modelData.text.replace(/ .*}/, "}")
                                label: modelData.label
                                bordered: true
                                onActivated: promptBox.insert(modelData.text)
                            }
                        }
                    }
                    Text {
                        visible: page.commands
                        width: parent.width
                        wrapMode: Text.WordWrap
                        text: qsTr("Those of snippets, such as {time} and {day}, work too.")
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                }
                Column {
                    width: (parent.width - parent.spacing) * 0.45
                    spacing: Tokens.padSmall

                    Flow {
                        width: parent.width
                        spacing: 2
                        Accessible.role: Accessible.Grouping
                        Accessible.name: qsTr("Icon")

                        Repeater {
                            model: ["emoji", "text", "pen", "check", "code", "quote", "bullets", "tasks", "heading", "link", "star", "info", "callout", "calculator", "note", "bell"]

                            IconButton {
                                required property string modelData

                                icon: modelData
                                label: qsTr("Icon: %1").arg(modelData)
                                checked: (page.form?.icon ?? "") === modelData
                                onActivated: page.change({
                                    icon: checked ? "" : modelData
                                })
                            }
                        }
                    }
                    TextArea {
                        id: tagsBox

                        width: parent.width
                        singleLine: true
                        tabMoves: true
                        label: qsTr("Tags, words to find it by")
                    }
                    SettingRow {
                        title: qsTr("Model")
                        description: page.backend.revision >= 0 && page.form ? page.backend.whereOf(page.form.model || page.defaultModel) : ""

                        TextButton {
                            text: page.modelName(page.form?.model ?? "")
                            label: qsTr("Model: %1. Change it").arg(text)
                            onClicked: page.choosing = !page.choosing
                        }
                    }
                    ModelPicker {
                        visible: page.choosing
                        width: parent.width
                        backend: page.backend
                        current: page.form?.model ?? ""
                        extra: [
                            {
                                ref: "",
                                label: qsTr("The default, on the page AI"),
                                where: page.backend.revision >= 0 ? page.backend.whereOf(page.defaultModel) : ""
                            }
                        ]
                        onClosed: page.choosing = false
                        onChosen: ref => {
                            page.change({
                                model: ref
                            });
                            page.choosing = false;
                        }
                    }
                    SettingRow {
                        visible: !page.commands && (page.form?.model ?? "") !== ""
                        title: qsTr("Only this model")
                        description: qsTr("Chats with this preset cannot change to another.")

                        Toggle {
                            checked: page.form?.locked ?? false
                            label: qsTr("Only this model")
                            onToggled: value => page.change({
                                    locked: value
                                })
                        }
                    }
                    SettingRow {
                        visible: page.commands
                        title: qsTr("How long it thinks first")
                        description: qsTr("For models that can. Others leave it out.")

                        PickList {
                            title: qsTr("How long it thinks first")
                            options: page.levels
                            current: page.form?.effort ?? ""
                            onChosen: value => page.change({
                                    effort: value
                                })
                        }
                    }
                    SettingRow {
                        visible: page.commands
                        title: qsTr("Creativity")
                        description: qsTr("None keeps to the likeliest words, high varies them.")

                        PickList {
                            title: qsTr("Creativity")
                            options: page.levels
                            current: page.form?.creativity ?? ""
                            onChosen: value => page.change({
                                    creativity: value
                                })
                        }
                    }
                    SettingRow {
                        visible: page.commands
                        title: qsTr("The answer")
                        description: (page.form?.output ?? "") === "type" ? qsTr("Shows first; Enter types it into the app you were in, where Daylayer's extension can. It is copied too.") : (page.form?.output === "copy" ? qsTr("Shows, and is copied when it is whole.") : qsTr("Shows; Enter does what you chose on the page AI."))

                        PickList {
                            title: qsTr("The answer")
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
                            current: page.form?.output ?? "show"
                            onChosen: value => page.change({
                                    output: value
                                })
                        }
                    }
                }
            }
            FormButtons {
                problem: page.problem
                onSaved: page.save()
                onCancelled: page.form = null
            }
        }
    }
}
