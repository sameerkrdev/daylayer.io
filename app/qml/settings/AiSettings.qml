// SPDX-License-Identifier: GPL-3.0-or-later
// The AI answers feature's settings: who answers, the pages with the providers, presets, commands
// and tools, the chats, and what the AI knows about the user.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property AiBackend backend
    signal opened(string page)
    property string choosing: "" // The preference whose model is being chosen.
    property bool deleting: false // Delete all was pressed once.
    readonly property var surfaces: [
        {
            key: "paletteAssistant",
            title: qsTr("Answer with"),
            description: qsTr("For all that has no model of its own. Nothing is sent until you ask.")
        },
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
    readonly property var usual: [
        {
            ref: "",
            label: qsTr("As above, under Answer with"),
            where: backend.revision >= 0 ? backend.whereOf("") : ""
        }
    ]
    // The pages, with how much is on each.
    readonly property var parts: [
        {
            page: "aiModels",
            title: qsTr("Models and providers"),
            description: qsTr("Who can answer, with a key or on this computer."),
            count: String(backend.models.length)
        },
        {
            page: "aiPresets",
            title: qsTr("Presets"),
            description: qsTr("Ready instructions and a model for chats."),
            count: String(backend.presets.length)
        },
        {
            page: "aiCommands",
            title: qsTr("Your AI commands"),
            description: qsTr("Prompts to run on the text you have selected."),
            count: String(backend.commands.length)
        },
        {
            page: "aiTools",
            title: qsTr("Tools"),
            description: qsTr("What the AI may read and do on this computer."),
            count: backend.tools.on ? String(backend.tools.tools.filter(tool => tool.on).length) : qsTr("Off")
        },
        {
            page: "aiServers",
            title: qsTr("MCP servers"),
            description: qsTr("Programs and services with more tools."),
            count: String(backend.tools.servers.length)
        },
        {
            page: "aiSkills",
            title: qsTr("Skills"),
            description: qsTr("Folders with instructions for a kind of task."),
            count: String(backend.tools.skills.length)
        },
        {
            page: "aiProjects",
            title: qsTr("Projects"),
            description: qsTr("Chats that belong together, with their own files."),
            count: String(backend.tools.projects.length)
        },
        {
            page: "aiAutomations",
            title: qsTr("Automations"),
            description: qsTr("Prompts that run at set times."),
            count: String(backend.automations.entries.length)
        }
    ]

    function modelName(ref) {
        return ref === "" ? qsTr("As above") : (special.concat(backend.models).find(entry => entry.ref === ref)?.label ?? ref);
    }

    spacing: Tokens.padMedium
    // Asks what runs on this computer only.
    Component.onCompleted: {
        backend.refreshModels();
        backend.lookForClaude();
    }

    Connections {
        // The star in a chat adds to them; what is shown here would be saved over it.
        function onChanged() {
            if (!profileBox.editing)
                profileBox.text = page.backend.profile;
            if (!rememberedBox.editing)
                rememberedBox.text = page.backend.remembered;
        }

        target: page.backend
    }

    SectionHeader {
        text: qsTr("Models")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Repeater {
                model: page.surfaces

                SettingRow {
                    id: surface

                    required property var modelData

                    title: modelData.title
                    description: modelData.description ?? ""

                    TextButton {
                        text: page.modelName(Preferences[surface.modelData.key])
                        label: qsTr("%1: %2. Change it").arg(surface.modelData.title).arg(text)
                        onClicked: page.choosing = page.choosing === surface.modelData.key ? "" : surface.modelData.key
                    }
                }
            }
            ModelPicker {
                visible: page.choosing !== ""
                width: parent.width
                backend: page.backend
                current: page.choosing === "" ? "" : Preferences[page.choosing]
                extra: page.choosing === "paletteAssistant" ? page.special : page.usual
                onClosed: page.choosing = ""
                onChosen: ref => {
                    Preferences[page.choosing] = ref;
                    page.choosing = "";
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("More to set up")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Repeater {
                model: page.parts

                SettingRow {
                    id: part

                    required property var modelData

                    title: modelData.title
                    description: modelData.description

                    // The whole row, not only its control.
                    HoverHandler {
                        parent: part
                        cursorShape: Qt.PointingHandCursor
                    }
                    TapHandler {
                        parent: part
                        onTapped: page.opened(part.modelData.page)
                    }
                    Row {
                        spacing: Tokens.space

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: part.modelData.count
                            color: Tokens.muted
                            font.pointSize: Tokens.textBody
                        }
                        IconButton {
                            icon: "chevron"
                            label: qsTr("Open %1").arg(part.modelData.title)
                            onActivated: page.opened(part.modelData.page)
                        }
                    }
                }
            }
        }
    }

    AiHabits {
        width: parent.width
    }

    SectionHeader {
        text: qsTr("What the AI knows about you")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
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
            AiMemory {
                width: parent.width
                backend: page.backend
            }
        }
    }

    SectionHeader {
        text: qsTr("Stored chats")
    }
    Card {
        width: parent.width

        SettingRow {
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
