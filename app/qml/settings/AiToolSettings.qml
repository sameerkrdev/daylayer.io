// SPDX-License-Identifier: GPL-3.0-or-later
// What the AI may use on this computer (AI-110 to AI-137): the switch for all of it, Daylayer's own
// tools, the folders and the search service they may use, skills, what other programs get, and the
// log.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property AiToolsBackend tools
    property string notice
    property bool showTools: false
    property bool showShared: false
    property bool showLog: false
    readonly property var own: tools.tools.filter(tool => tool.server === "")
    readonly property var sites: [
        {
            value: "",
            label: qsTr("None")
        },
        {
            value: "brave",
            label: "Brave"
        },
        {
            value: "tavily",
            label: "Tavily"
        },
        {
            value: "searxng",
            label: "SearXNG"
        }
    ]
    property string site: tools.search.kind

    spacing: Tokens.padMedium
    Component.onCompleted: tools.lookForKey()

    Connections {
        function onMessage(text: string) {
            page.notice = text;
        }

        target: page.tools
    }

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "grid"
                title: qsTr("Tools for the AI")
                description: qsTr("Lets a chat in the chat window use what you turn on here. Off stops everything: tools, servers, automations and what other programs get. A text that the AI reads can try to mislead it, so each change is shown to you first, and nothing that sends or runs something can be allowed for good.")

                Toggle {
                    checked: page.tools.on
                    label: qsTr("Tools for the AI")
                    onToggled: value => page.tools.on = value
                }
            }
            SettingRow {
                visible: page.tools.on
                icon: "sliders"
                title: qsTr("Daylayer's own tools")
                description: qsTr("%1 of %2 are on. What they read goes to the model you chat with.").arg(page.own.filter(tool => tool.on).length).arg(page.own.length)

                TextButton {
                    text: page.showTools ? qsTr("Close") : qsTr("Choose…")
                    onClicked: page.showTools = !page.showTools
                }
            }
            AiToolList {
                visible: page.tools.on && page.showTools
                width: parent.width
                tools: page.tools
                rows: page.own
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

    Card {
        visible: page.tools.on
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            SettingRow {
                icon: "folder"
                title: qsTr("Folders the AI may read")
                description: qsTr("For the file tools. Hidden files, and names that look like keys or passwords, are left out. A secret inside an ordinary file is not noticed.")

                TextButton {
                    icon: "plus"
                    text: qsTr("Add…")
                    label: qsTr("Add a folder the AI may read")
                    onClicked: page.tools.addFolder()
                }
            }
            Repeater {
                model: page.tools.folders

                SettingRow {
                    id: folder

                    required property string modelData

                    title: modelData

                    IconButton {
                        icon: "trash"
                        label: qsTr("The AI may no longer read %1").arg(folder.modelData)
                        onActivated: page.tools.removeFolder(folder.modelData)
                    }
                }
            }
            Divider {
                width: parent.width
            }
            SettingRow {
                icon: "search"
                title: qsTr("Search service")
                description: qsTr("For the tool that searches the web, with your own account there. The service sees each search, after you allowed it.")

                Segmented {
                    options: page.sites
                    current: page.site
                    onChosen: value => {
                        page.site = value;
                        searchProblem.text = value === "searxng" ? "" : page.tools.setSearch(value, "", "");
                    }
                }
            }
            TextArea {
                id: searchAddress

                visible: page.site === "searxng"
                width: parent.width
                singleLine: true
                label: qsTr("Its address, such as https://search.example.com")
                Component.onCompleted: text = page.tools.search.address
            }
            Row {
                visible: page.site !== ""
                spacing: Tokens.padSmall

                PassphraseField {
                    id: searchKey

                    label: page.tools.search.hasKey ? qsTr("A new key; empty keeps the one there is") : qsTr("Its key, kept in the keyring")
                }
                TextButton {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Save")
                    label: qsTr("Save the search service")
                    onClicked: {
                        searchProblem.text = page.tools.setSearch(page.site, searchAddress.text, searchKey.text);
                        if (searchProblem.text === "")
                            searchKey.text = "";
                    }
                }
            }
            Text {
                id: searchProblem

                visible: text !== ""
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Tokens.error
                font.pointSize: Tokens.textHint
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
        }
    }

    Card {
        visible: page.tools.on
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            SettingRow {
                icon: "note"
                title: qsTr("Skills")
                description: qsTr("Folders with a SKILL.md: instructions that the AI follows when a task fits, or when you name one with @. It only reads them; programs in them are not run. Turn on only what you have read.")

                TextButton {
                    icon: "plus"
                    text: qsTr("Add…")
                    label: qsTr("Add a folder with skills")
                    onClicked: page.tools.addSkillFolder()
                }
            }
            Repeater {
                model: page.tools.skillFolders

                SettingRow {
                    id: skillFolder

                    required property string modelData

                    icon: "folder"
                    title: modelData

                    IconButton {
                        icon: "trash"
                        label: qsTr("Leave out the skills of %1").arg(skillFolder.modelData)
                        onActivated: page.tools.removeSkillFolder(skillFolder.modelData)
                    }
                }
            }
            Repeater {
                model: page.tools.skills

                SettingRow {
                    id: skill

                    required property var modelData

                    title: "@" + modelData.name
                    description: modelData.description

                    Toggle {
                        checked: skill.modelData.on
                        label: skill.modelData.name
                        onToggled: value => page.tools.setSkillOn(skill.modelData.folder, value)
                    }
                }
            }
        }
    }

    Card {
        visible: page.tools.on
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            SettingRow {
                icon: "monitor"
                title: qsTr("Daylayer for other AI programs")
                description: qsTr("Programs such as Claude Code can start “daylayer mcp” and use what you share here. Any program of yours can do so without asking, and what it does with the answers is out of Daylayer's hands. Only tools that read can be shared.")

                Toggle {
                    checked: page.tools.shares
                    label: qsTr("Daylayer for other AI programs")
                    onToggled: value => page.tools.shares = value
                }
            }
            Repeater {
                model: page.tools.shares ? page.own.filter(tool => tool.canShare) : []

                SettingRow {
                    id: shared

                    required property var modelData

                    title: modelData.title

                    Toggle {
                        checked: shared.modelData.shared
                        label: qsTr("Share: %1").arg(shared.modelData.title)
                        onToggled: value => page.tools.setToolShared(shared.modelData.name, value)
                    }
                }
            }
            Text {
                visible: page.tools.shares
                x: 34
                width: parent.width - x
                text: qsTr("In Claude Code: claude mcp add daylayer -- daylayer mcp\nOther programs take this:\n%1").arg(page.tools.clientSetup())
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Tokens.muted
                font.family: "monospace"
                font.pointSize: Tokens.textHint
            }
        }
    }

    Card {
        visible: page.tools.on
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            SettingRow {
                icon: "info"
                title: qsTr("Log")
                description: qsTr("Every call of a tool: when, from which chat, with what, and what came of it. The last 500 stay on this computer, unless chats are not saved.")

                Row {
                    spacing: Tokens.padSmall

                    TextButton {
                        text: page.showLog ? qsTr("Close") : qsTr("Show")
                        label: qsTr("Show the log")
                        onClicked: page.showLog = !page.showLog
                    }
                    TextButton {
                        text: qsTr("Clear")
                        label: qsTr("Clear the log")
                        onClicked: page.tools.clearLog()
                    }
                }
            }
            ListView {
                visible: page.showLog
                x: 34
                width: parent.width - x
                height: Math.min(320, contentHeight)
                clip: true
                spacing: Tokens.padSmall
                model: page.showLog ? page.tools.calls : []
                boundsBehavior: Flickable.StopAtBounds
                Accessible.role: Accessible.List
                Accessible.name: qsTr("Log")

                delegate: Text {
                    required property var modelData

                    width: ListView.view.width
                    text: [modelData.time, modelData.from, modelData.tool, modelData.outcome].join("  ·  ") + (modelData.arguments ? "\n" + modelData.arguments : "")
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 8
                    elide: Text.ElideRight
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                    Accessible.role: Accessible.ListItem
                    Accessible.name: text
                }
            }
        }
    }
}
