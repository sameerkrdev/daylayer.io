// SPDX-License-Identifier: GPL-3.0-or-later
// Automations (AI-135): prompts that run by themselves while Daylayer runs. The form says where
// their text goes, and which tools may do more than read.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property AiBackend backend
    readonly property AutomationsBackend automations: backend.automations
    property var form: null // {id, model, kind, days, tools, chat}
    // To start from. "@" names the tools they need, where those are on.
    readonly property var examples: [
        {
            name: qsTr("My day"),
            prompt: qsTr("@calendar @reminders Look at my events and reminders for today. List them in order, say where two are at the same time, and name up to three things to prepare."),
            kind: "daily",
            at: "08:00",
            days: [1, 2, 3, 4, 5]
        },
        {
            name: qsTr("What I wrote down"),
            prompt: qsTr("@notes Read the notes I changed last. List what is still open in them, the oldest first, with the note's title."),
            kind: "daily",
            at: "17:00",
            days: [5]
        },
        {
            name: qsTr("Room to work"),
            prompt: qsTr("@calendar Find the free times on the next five weekdays that are at least two hours long, and suggest one a day for quiet work."),
            kind: "daily",
            at: "16:00",
            days: [7]
        },
        {
            name: qsTr("One word a day"),
            prompt: qsTr("Teach me one Spanish word: its meaning, how it is said, and two short sentences with it. Not one that is already in this chat."),
            kind: "daily",
            at: "12:30",
            days: []
        },
        {
            name: qsTr("News about a subject"),
            prompt: qsTr("@web Search for what was published about Linux desktops this week. Give five results that differ from each other, one sentence each, with the address."),
            kind: "daily",
            at: "09:00",
            days: [6]
        },
        {
            name: qsTr("Before the month ends"),
            prompt: qsTr("Remind me of what is due at the end of a month: invoices, receipts, a backup. Ask me about each in one short list."),
            kind: "cron",
            cron: "0 10 25 * *"
        }
    ]
    property bool choosing: false
    property string problem
    readonly property var dayNames: [1, 2, 3, 4, 5, 6, 7].map(day => Qt.locale().dayName(day % 7, Locale.ShortFormat))
    // Those that need a word from the user, by name.
    readonly property var stronger: backend.tools.tools.filter(tool => tool.on && tool.kind !== "reads")

    function edit(entry) {
        nameBox.text = entry.name ?? "";
        promptBox.text = entry.prompt ?? "";
        onceBox.text = entry.once ?? "";
        hoursBox.value = entry.hours ?? 1;
        atBox.text = entry.at || "09:00";
        cronBox.text = entry.cron || "0 9 * * 1-5";
        problem = "";
        choosing = false;
        form = {
            id: entry.id ?? "",
            model: entry.model ?? "",
            kind: entry.kind ?? "daily",
            days: Array.from(entry.days ?? []),
            tools: Array.from(entry.tools ?? []),
            chat: entry.chat ?? ""
        };
    }

    function change(values) {
        form = Object.assign({}, form, values);
    }

    function flip(list, value) {
        return list.includes(value) ? list.filter(entry => entry !== value) : list.concat([value]);
    }

    function save() {
        problem = automations.save(Object.assign({}, form, {
            name: nameBox.text,
            prompt: promptBox.text,
            once: onceBox.text,
            hours: hoursBox.value,
            at: atBox.text,
            cron: cronBox.text
        }));
        if (problem === "")
            form = null;
    }

    Column {
        width: parent.width
        spacing: Tokens.padSmall

        SettingRow {
            icon: "timer"
            title: qsTr("Automations")
            description: qsTr("Prompts that run at set times while Daylayer runs. What was missed runs once when Daylayer is back. The answer is a new chat or goes on in one that you choose, and a notification tells you.")

            TextButton {
                icon: "plus"
                text: qsTr("New")
                label: qsTr("New automation")
                onClicked: card.edit({})
            }
        }
        Column {
            visible: card.form !== null
            width: parent.width
            spacing: Tokens.padSmall

            Text {
                visible: card.form?.id === ""
                text: qsTr("Start from an example, or write your own:")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            Flow {
                visible: card.form?.id === ""
                width: parent.width
                spacing: Tokens.space

                Repeater {
                    model: card.examples

                    IconButton {
                        required property var modelData

                        text: modelData.name
                        label: qsTr("Fill in the example: %1").arg(modelData.name)
                        bordered: true
                        onActivated: card.edit(modelData)
                    }
                }
            }
            TextArea {
                id: nameBox

                width: parent.width
                singleLine: true
                label: qsTr("Name")
            }
            TextArea {
                id: promptBox

                width: parent.width
                implicitHeight: 100
                wraps: true
                label: qsTr("Prompt, such as: List my meetings today and what to prepare")
            }
            SettingRow {
                icon: "callout"
                title: qsTr("The answer")
                description: (card.form?.chat ?? "") === "" ? qsTr("In a new chat each time.") : qsTr("At the end of this chat, with its model and all that is in it. While it is busy, the automation waits.")

                PickList {
                    title: qsTr("The chat it goes into")
                    options: [
                        {
                            value: "",
                            label: qsTr("A new chat")
                        }
                    ].concat((card.form !== null && card.backend.revision >= 0 ? card.backend.findChats("") : []).map(chat => ({
                                value: chat.id,
                                label: chat.title
                            })))
                    current: card.form?.chat ?? ""
                    onChosen: value => {
                        card.choosing = false;
                        card.change({
                            chat: value
                        });
                    }
                }
            }
            SettingRow {
                icon: "layers"
                title: qsTr("Model")
                description: card.backend.revision >= 0 && card.form ? qsTr("%1, each time it runs, with what its tools read.").arg(card.automations.whereFor(card.form.model, card.form.chat)) : ""

                TextButton {
                    visible: (card.form?.chat ?? "") === ""
                    text: card.form?.model ? card.form.model : qsTr("As above")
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
                icon: "calendar"
                title: qsTr("When")

                Segmented {
                    options: [
                        {
                            value: "daily",
                            label: qsTr("On days")
                        },
                        {
                            value: "hourly",
                            label: qsTr("Every few hours")
                        },
                        {
                            value: "once",
                            label: qsTr("Once")
                        },
                        {
                            value: "cron",
                            label: qsTr("Cron")
                        }
                    ]
                    current: card.form?.kind ?? "daily"
                    onChosen: value => card.change({
                            kind: value
                        })
                }
            }
            Row {
                visible: card.form?.kind === "daily"
                x: 34
                spacing: Tokens.space

                TextArea {
                    id: atBox

                    implicitWidth: 80
                    singleLine: true
                    label: qsTr("Time")
                }
                Repeater {
                    model: 7

                    IconButton {
                        required property int index
                        readonly property int day: index + 1

                        anchors.verticalCenter: parent.verticalCenter
                        text: card.dayNames[index]
                        label: text
                        bordered: true
                        checked: (card.form?.days ?? []).includes(day)
                        onActivated: card.change({
                            days: card.flip(card.form.days, day)
                        })
                    }
                }
                Text {
                    visible: (card.form?.days ?? []).length === 0
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Every day")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }
            Stepper {
                id: hoursBox

                visible: card.form?.kind === "hourly"
                x: 34
                from: 1
                to: 24
                label: qsTr("Hours between two runs")
                onMoved: value => hoursBox.value = value
            }
            TextArea {
                id: onceBox

                visible: card.form?.kind === "once"
                x: 34
                implicitWidth: 260
                singleLine: true
                label: qsTr("When, such as 2026-12-24 09:00")
            }
            Column {
                visible: card.form?.kind === "cron"
                x: 34
                width: parent.width - x
                spacing: Tokens.space

                TextArea {
                    id: cronBox

                    width: 260
                    singleLine: true
                    monospace: true
                    label: qsTr("Minute, hour, day, month, weekday")
                }
                Text {
                    readonly property var times: parent.visible ? card.automations.nextTimes(cronBox.text) : []

                    width: parent.width
                    text: times.length > 0 ? qsTr("Next: %1").arg(times.join("  ·  ")) : qsTr("Five fields: minute, hour, day, month and weekday (0 or 7 is Sunday), with * for every, 1-5, 1,3 and */15. No names.")
                    wrapMode: Text.WordWrap
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }
            SettingRow {
                visible: card.stronger.length > 0
                icon: "grid"
                title: qsTr("Tools that do more than read")
                description: qsTr("It has the reading tools that are on. Any of these that you add still asks in the chat before each use, unless you always allow it, and waits an hour at most.")
            }
            Flow {
                visible: card.stronger.length > 0
                x: 34
                width: parent.width - x
                spacing: Tokens.space

                Repeater {
                    model: card.stronger

                    IconButton {
                        required property var modelData

                        text: modelData.title
                        label: qsTr("May use: %1").arg(modelData.title)
                        bordered: true
                        checked: (card.form?.tools ?? []).includes(modelData.name)
                        onActivated: card.change({
                            tools: card.flip(card.form.tools, modelData.name)
                        })
                    }
                }
            }
            Text {
                visible: card.problem !== ""
                width: parent.width
                text: card.problem
                wrapMode: Text.WordWrap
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
            model: card.automations.entries

            SettingRow {
                id: entry

                required property var modelData

                title: modelData.name
                description: modelData.next + "  ·  " + modelData.where

                Row {
                    spacing: 2

                    IconButton {
                        icon: "play"
                        label: qsTr("Run %1 now").arg(entry.modelData.name)
                        onActivated: card.automations.runNow(entry.modelData.id)
                    }
                    IconButton {
                        icon: "pen"
                        label: qsTr("Edit %1").arg(entry.modelData.name)
                        onActivated: card.edit(entry.modelData)
                    }
                    IconButton {
                        icon: "trash"
                        label: qsTr("Delete %1").arg(entry.modelData.name)
                        onActivated: card.automations.remove(entry.modelData.id)
                    }
                    Toggle {
                        anchors.verticalCenter: parent.verticalCenter
                        checked: entry.modelData.on
                        label: entry.modelData.name
                        onToggled: value => card.automations.setOn(entry.modelData.id, value)
                    }
                }
            }
        }
    }
}
