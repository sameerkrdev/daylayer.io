// SPDX-License-Identifier: GPL-3.0-or-later
// Home, the first page of the window: one search over all tools, what the user worked on last, and
// every app and tool to start. `ran` starts a command, `opened` goes to a page of the settings.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property var launcher: backend.launcher
    readonly property string query: input.text.trim()
    property var found: []
    property var recent: []
    property bool all: false // Every feature, in place of the quick tools.
    // `behind`: it works on what is behind this window, which closes first.
    readonly property var apps: [
        {
            run: "notes.open",
            feature: "notes",
            icon: "note",
            tint: "#FF9F0A",
            name: qsTr("Notes"),
            detail: qsTr("Write, plan, keep lists")
        },
        {
            run: "media.editor",
            feature: "media",
            icon: "film",
            tint: "#5E5CE6",
            name: qsTr("Video editor"),
            detail: qsTr("Cut, text, music, export")
        },
        {
            run: "capture.open-image",
            feature: "screenshot",
            icon: "image",
            tint: "#0A84FF",
            name: qsTr("Image editor"),
            detail: qsTr("Mark up, fix, frame")
        },
        {
            run: "media.download",
            feature: "media",
            icon: "download",
            tint: "#FF375F",
            name: qsTr("Video downloader"),
            detail: qsTr("From a web address")
        },
        {
            run: "media.tools",
            feature: "media",
            icon: "layers",
            tint: "#30B158",
            name: qsTr("File tools"),
            detail: qsTr("Shrink, convert, PDF")
        },
        {
            run: "capture.screenshot",
            feature: "screenshot",
            behind: true,
            icon: "camera",
            tint: "#D6336C",
            name: qsTr("Screenshot"),
            detail: qsTr("Area, window, tall page")
        },
        {
            run: "capture.record",
            feature: "recording",
            behind: true,
            icon: "record",
            tint: "#D70015",
            name: qsTr("Record the screen"),
            detail: qsTr("With sound and webcam")
        },
        {
            run: "ai.chat",
            feature: "ai",
            icon: "emoji",
            tint: "#9B3FCF",
            name: qsTr("AI chat"),
            detail: qsTr("Ask, or work on text")
        },
        {
            run: "page.monitor",
            feature: "monitor",
            icon: "monitor",
            tint: "#248A4B",
            name: qsTr("Monitor"),
            detail: qsTr("Processor, memory, apps")
        },
        {
            run: "look.open",
            feature: "look",
            icon: "theme",
            tint: "#B8730A",
            name: qsTr("Customise"),
            detail: qsTr("Look of your desktop")
        }
    ]
    readonly property var quick: [
        {
            run: "capture.read-text",
            feature: "reader",
            behind: true,
            icon: "text",
            tint: "#30B158",
            name: qsTr("Copy text from the screen")
        },
        {
            run: "palette.dictate",
            feature: "dictation",
            behind: true,
            icon: "microphone",
            tint: "#FF453A",
            name: qsTr("Dictate")
        },
        {
            run: "page.clipboard",
            feature: "clipboard",
            behind: true,
            icon: "clipboard",
            tint: "#0A84FF",
            name: qsTr("Clipboard")
        },
        {
            run: "page.emoji",
            feature: "emoji",
            behind: true,
            icon: "emoji",
            tint: "#FF9F0A",
            name: qsTr("Emoji")
        },
        {
            run: "palette.translate",
            feature: "translate",
            icon: "text",
            tint: "#5E5CE6",
            name: qsTr("Translate")
        },
        {
            run: "palette.pick-color",
            feature: "colorPicker",
            behind: true,
            icon: "picker",
            tint: "#FF375F",
            name: qsTr("Pick a colour")
        },
        {
            run: "page.reminders",
            feature: "everyday",
            icon: "timer",
            tint: "#FF9F0A",
            name: qsTr("Timers and to-dos")
        },
        {
            run: "page.focus",
            feature: "focus",
            icon: "accent",
            tint: "#5E5CE6",
            name: qsTr("Focus time")
        },
        {
            page: "arrange",
            feature: "windows",
            icon: "sidebar",
            tint: "#0A84FF",
            name: qsTr("Window layouts")
        },
        {
            run: "desk.edit",
            feature: "desktopWidgets",
            behind: true,
            icon: "grid",
            tint: "#30B158",
            name: qsTr("Desktop widgets")
        },
        {
            run: "dev.data",
            feature: "developer",
            icon: "code",
            tint: "#30B0C7",
            name: qsTr("Databases and requests")
        },
        {
            run: "dev.containers",
            feature: "docker",
            icon: "layers",
            tint: "#2396ED",
            name: qsTr("Containers")
        }
    ]
    signal opened(string page)
    signal ran(string id, bool behind)

    function edit(): void {
        input.forceActiveFocus();
        input.selectAll();
    }
    function find(): void {
        found = page.query === "" ? [] : page.launcher.findEverywhere(page.query);
    }
    function isOn(tool: var): bool {
        return Preferences[ExtensionCatalog.find(tool.feature).setting] === true;
    }
    function start(tool: var): void {
        if (!isOn(tool))
            opened(tool.feature);
        else if (tool.page)
            opened(tool.page);
        else
            ran(tool.run, tool.behind === true);
    }
    function look(): void {
        recent = RecentThings.newest([], 4);
    }

    spacing: Tokens.padLarge
    Component.onCompleted: look()

    // It may have changed in another window meanwhile.
    Connections {
        function onActiveChanged() {
            if (page.Window.active)
                page.look();
        }

        target: page.Window.window
    }
    Connections {
        function onFoundMore() {
            later.restart();
        }

        target: page.launcher
    }
    Timer {
        id: later

        interval: 120
        onTriggered: page.find()
    }

    Rectangle {
        width: parent.width
        height: 52
        radius: 14
        color: Tokens.surface
        border.color: input.activeFocus ? Tokens.focus : Tokens.border

        Halo {
            shown: input.activeFocus
        }

        Icon {
            id: glass

            x: Tokens.padLarge
            anchors.verticalCenter: parent.verticalCenter
            name: "search"
            color: Tokens.muted
        }
        TextInput {
            id: input

            anchors.left: glass.right
            anchors.leftMargin: Tokens.padMedium
            anchors.right: clear.visible ? clear.left : parent.right
            anchors.rightMargin: Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            clip: true
            color: Tokens.text
            selectionColor: Tokens.accentFill
            selectedTextColor: Tokens.onAccent
            font.pointSize: Tokens.textBody * 1.15
            activeFocusOnTab: true
            Accessible.role: Accessible.EditableText
            Accessible.name: hint.text
            onTextEdited: later.restart()
            // Escape empties it first.
            Keys.onShortcutOverride: event => event.accepted = event.key === Qt.Key_Escape && text !== ""
            Keys.onEscapePressed: event => {
                event.accepted = text !== "";
                input.clear();
                page.find();
            }

            Text {
                id: hint

                visible: input.text === ""
                width: parent.width
                text: qsTr("Search notes, files, downloads, copied text, words in screenshots…")
                elide: Text.ElideRight
                color: Tokens.muted
                font: input.font
                Accessible.ignored: true
            }
        }
        MouseArea {
            anchors.fill: input
            cursorShape: Qt.IBeamCursor
            acceptedButtons: Qt.NoButton
        }
        TextButton {
            id: clear

            visible: input.text !== ""
            anchors.right: parent.right
            anchors.rightMargin: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Clear")
            onClicked: {
                input.clear();
                page.find();
                input.forceActiveFocus();
            }
        }
    }
    HomeSearch {
        visible: page.query !== ""
        width: parent.width
        query: page.query
        found: page.found
    }

    Column {
        visible: page.query === "" && page.recent.length > 0
        width: parent.width
        spacing: Tokens.padSmall

        Heading {
            text: qsTr("Go on where you were")
        }
        Cells {
            most: 4
            least: 230

            Repeater {
                model: page.recent

                ThingCard {
                    required property var modelData

                    width: (parent as Cells).cell
                    thing: modelData
                }
            }
        }
    }
    Column {
        visible: page.query === ""
        width: parent.width
        spacing: Tokens.padSmall

        Heading {
            text: qsTr("Apps")
        }
        Cells {
            most: 5
            least: 170

            Repeater {
                model: page.apps

                HomeTile {
                    required property var modelData

                    width: (parent as Cells).cell
                    icon: modelData.icon
                    tint: modelData.tint
                    name: modelData.name
                    detail: modelData.detail
                    on: page.isOn(modelData)
                    onChosen: page.start(modelData)
                }
            }
        }
    }
    Column {
        visible: page.query === ""
        width: parent.width

        Item {
            width: parent.width
            height: 32

            Heading {
                anchors.verticalCenter: parent.verticalCenter
                text: page.all ? qsTr("All features") : qsTr("Quick tools")
            }
            TextButton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                quiet: true
                text: page.all ? qsTr("Show the quick tools") : qsTr("Show all %1 features").arg(ExtensionCatalog.all.length)
                onClicked: page.all = !page.all
            }
        }
        Cells {
            most: 4
            least: 210
            spacing: 0

            Repeater {
                model: page.all ? ExtensionCatalog.all : page.quick

                HomeTile {
                    required property var modelData

                    width: (parent as Cells).cell
                    small: true
                    icon: modelData.icon
                    tint: modelData.tint
                    name: modelData.name
                    on: page.all ? Preferences[modelData.setting] === true : page.isOn(modelData)
                    // All of them: to their pages, which say what each can do.
                    onChosen: page.all ? page.opened(modelData.id) : page.start(modelData)
                }
            }
        }
    }

    component Heading: Text {
        color: Tokens.text
        font.pointSize: Tokens.textBody * 1.1
        font.weight: Font.Bold
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }
    // Columns of the same width: `most`, or fewer where they would be narrower than `least`.
    component Cells: Flow {
        property int most
        property int least
        readonly property int columns: Math.max(1, Math.min(most, Math.floor((width + spacing) / (least + spacing))))
        readonly property real cell: Math.floor((width - (columns - 1) * spacing) / columns)

        width: parent?.width ?? 0
        spacing: Tokens.padMedium
    }
}
