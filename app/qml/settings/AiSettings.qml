// SPDX-License-Identifier: GPL-3.0-or-later
// The AI answers feature's settings: who answers, the providers, the chats, what the AI knows
// about the user, and the user's AI commands and presets.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property AiBackend backend
    property bool choosing: false
    // One of the surfaces has a model of its own, or the user asked for the rows.
    property bool apart: surfaces.some(entry => Preferences[entry.key] !== "")
    property string surface: "" // The preference whose model is being chosen.
    readonly property var surfaces: [
        {
            key: "aiQuickModel",
            title: qsTr("Questions in the palette")
        },
        {
            key: "aiChatModel",
            title: qsTr("New chats in the window")
        },
        {
            key: "aiCommandModel",
            title: qsTr("AI commands")
        }
    ]
    property bool deleting: false // Delete all was pressed once.
    property string notice
    readonly property var special: [
        {
            ref: "auto",
            label: qsTr("Automatic"),
            where: qsTr("Ollama if it is there, else Claude Code, else a server you added on this computer")
        },
        {
            ref: "off",
            label: qsTr("Off"),
            where: qsTr("Nothing answers")
        }
    ]
    readonly property string answerer: (special.concat(backend.models).find(entry => entry.ref === Preferences.paletteAssistant) || {
            label: Preferences.paletteAssistant
        }).label

    function modelName(ref) {
        return ref === "" ? qsTr("As above") : (backend.models.find(entry => entry.ref === ref)?.label ?? ref);
    }

    spacing: Tokens.padMedium
    // Asks what runs on this computer only.
    // A part of the page that is closed at first.
    component Fold: Card {
        id: fold

        property string icon
        property string title
        property string description
        property bool open: false

        width: parent ? parent.width : 0

        SettingRow {
            width: parent.width
            icon: fold.icon
            title: fold.title
            description: fold.description

            TextButton {
                text: fold.open ? qsTr("Hide") : qsTr("Show")
                label: fold.title + ": " + text
                onClicked: fold.open = !fold.open
            }
        }
    }

    Component.onCompleted: {
        backend.refreshModels();
        backend.lookForClaude();
    }

    Connections {
        function onMessage(text: string) {
            page.notice = text;
        }
        // The star in a chat adds to them; what is shown here would be saved over it.
        function onChanged() {
            if (!profileBox.editing)
                profileBox.text = page.backend.profile;
            if (!rememberedBox.editing)
                rememberedBox.text = page.backend.remembered;
        }

        target: page.backend
    }
    Connections {
        function onPaletteAssistantChanged() {
            saved.restart();
        }
        function onAiQuickModelChanged() {
            saved.restart();
        }
        function onAiChatModelChanged() {
            saved.restart();
        }
        function onAiCommandModelChanged() {
            saved.restart();
        }

        target: Preferences
    }
    Timer {
        id: saved

        interval: 700 // Settings are written after half a second.
        onTriggered: page.backend.readDefault()
    }

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "layers"
                title: qsTr("Answer with")
                description: qsTr("For questions, chats and AI commands that have no model of their own. Nothing is sent until you ask.")

                TextButton {
                    text: page.answerer
                    label: qsTr("Answer with %1. Change it").arg(page.answerer)
                    onClicked: page.choosing = !page.choosing
                }
            }
            ModelPicker {
                visible: page.choosing
                width: parent.width
                backend: page.backend
                current: Preferences.paletteAssistant
                extra: page.special
                onClosed: page.choosing = false
                onChosen: ref => {
                    Preferences.paletteAssistant = ref;
                    page.choosing = false;
                }
            }
            TextButton {
                visible: !page.apart
                text: qsTr("Use different models for the palette, chats and commands")
                onClicked: page.apart = true
            }
            Repeater {
                model: page.apart ? page.surfaces : []

                SettingRow {
                    id: surfaceRow

                    required property var modelData

                    icon: "layers"
                    title: modelData.title

                    TextButton {
                        text: page.modelName(Preferences[surfaceRow.modelData.key])
                        label: qsTr("%1: %2. Change it").arg(surfaceRow.modelData.title).arg(text)
                        onClicked: page.surface = page.surface === surfaceRow.modelData.key ? "" : surfaceRow.modelData.key
                    }
                }
            }
            ModelPicker {
                visible: page.surface !== ""
                width: parent.width
                backend: page.backend
                current: page.surface === "" ? "" : Preferences[page.surface]
                extra: [
                    {
                        ref: "",
                        label: qsTr("As above, under Answer with"),
                        where: page.backend.revision >= 0 ? page.backend.whereOf("") : ""
                    }
                ]
                onClosed: page.surface = ""
                onChosen: ref => {
                    Preferences[page.surface] = ref;
                    page.surface = "";
                }
            }
        }
    }

    AiProviders {
        width: parent.width
        backend: page.backend
    }
    AiModels {
        width: parent.width
        backend: page.backend
    }

    AiHabits {
        width: parent.width
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "callout"
                title: qsTr("Save chats")
                description: qsTr("On this computer, in files that only you can read. Off, new messages are kept until Daylayer ends; chats saved before stay until you delete them. AI commands are never saved, unless you go on with one in the chat window.")

                Toggle {
                    checked: Preferences.aiHistory
                    label: qsTr("Save chats")
                    onToggled: value => Preferences.aiHistory = value
                }
            }
            SettingRow {
                icon: "keyboard"
                title: qsTr("Send with")
                description: qsTr("In the chat window. Shift+Enter always starts a new line.")

                Segmented {
                    options: [
                        {
                            value: "enter",
                            label: qsTr("Enter")
                        },
                        {
                            value: "control",
                            label: qsTr("Ctrl+Enter")
                        }
                    ]
                    current: Preferences.aiSendKey
                    onChosen: value => Preferences.aiSendKey = value
                }
            }
            SettingRow {
                icon: "trash"
                title: qsTr("Delete all chats")
                description: qsTr("Pinned, archived and recently deleted ones too. This cannot be undone.")

                TextButton {
                    text: page.deleting ? qsTr("Delete them all?") : qsTr("Delete")
                    onClicked: {
                        if (page.deleting)
                            page.backend.removeAllChats();
                        page.deleting = !page.deleting;
                    }
                }
            }
        }
    }

    Fold {
        id: memory

        icon: "star"
        title: qsTr("Memory")
        description: qsTr("What you want the AI to know about you.")
    }
    Card {
        visible: memory.open
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "info"
                title: qsTr("About you")
                description: qsTr("Goes along with every question and chat, to whoever answers. AI commands leave it out. Empty sends nothing.")
            }
            TextArea {
                id: profileBox

                width: parent.width
                implicitHeight: 80
                wraps: true
                label: qsTr("Such as: I am a nurse in Pune. Answer briefly.")
                Component.onCompleted: text = page.backend.profile
                onEdited: text => page.backend.profile = text
            }
            SettingRow {
                icon: "star"
                title: qsTr("Remembered")
                description: qsTr("One thing a line, sent like the text above. Only what you add here or with the star under a message of yours; the AI adds nothing here.")
            }
            TextArea {
                id: rememberedBox

                width: parent.width
                implicitHeight: 80
                wraps: true
                label: qsTr("Nothing yet")
                Component.onCompleted: text = page.backend.remembered
                onEdited: text => page.backend.remembered = text
            }
        }
    }

    Card {
        visible: memory.open
        width: parent.width

        AiMemory {
            width: parent.width
            backend: page.backend
        }
    }
    Fold {
        id: entries

        icon: "text"
        title: qsTr("Commands and presets")
        description: qsTr("Ready questions for the text you have selected, and ready settings for chats.")
    }
    AiEntries {
        visible: entries.open
        width: parent.width
        backend: page.backend
        kind: "command"
    }
    AiEntries {
        width: parent.width
        backend: page.backend
        kind: "preset"
        visible: entries.open
    }

    Card {
        visible: entries.open || page.notice !== ""
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            SettingRow {
                icon: "folder"
                title: qsTr("Import and export")
                description: qsTr("Your own AI commands and presets, as a JSON file in Downloads. Models are left out, so a file from elsewhere cannot choose where your text goes.")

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
            Text {
                visible: page.notice !== ""
                width: parent.width
                text: page.notice
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Tokens.muted
                font.pointSize: Tokens.textHint
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
        }
    }
    Fold {
        id: toolsFold

        icon: "sliders"
        title: qsTr("Tools and projects")
        description: qsTr("What the AI may do on this computer, and chats with files of their own.")
    }
    AiToolSettings {
        visible: toolsFold.open
        width: parent.width
        tools: page.backend.tools
    }
    AiServers {
        visible: toolsFold.open && page.backend.tools.on
        width: parent.width
        tools: page.backend.tools
    }
    AiAutomations {
        visible: toolsFold.open && page.backend.tools.on
        width: parent.width
        backend: page.backend
    }
    AiProjects {
        visible: toolsFold.open
        width: parent.width
        backend: page.backend
    }
}
