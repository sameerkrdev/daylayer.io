// SPDX-License-Identifier: GPL-3.0-or-later
// One feature's page, everything about it in one place: its switch, its settings
// (`settingsPage`, if it has any), pictures, how to use it, its keys and what to know. `entry` is an
// ExtensionCatalog entry.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: detail

    required property var entry
    required property SettingsBackend backend
    property Component settingsPage: null
    property var commands: []
    property var skipped: [] // Ready keys that something else has.
    property bool allCommands: false
    property string said // After turning the GNOME extension on.

    // Whether everything it needs is known to be there.
    readonly property bool complete: (entry.companion === true || (entry.programs ?? []).length > 0) && (entry.companion !== true || backend.companionRuns) && (entry.programs ?? []).every(([program]) => LocalTools.has(program))

    function refresh() {
        commands = Preferences[entry.setting] ? backend.commandsOf(entry.id) : [];
    }
    function turn(on: bool): void {
        Preferences[entry.setting] = on;
        DesktopExtras.changed(); // Its icon in the top bar.
        // The palette lists its commands a moment later.
        commandsLater.restart();
    }
    // Those of the entry's ready keys that are free, for commands without any.
    function freeKeys(): var {
        return (entry.keys ?? []).filter(([id, keys]) => commands.some(command => command.id === id && command.keys === "") && !backend.keyClash(id, keys).text);
    }

    spacing: Tokens.padMedium
    Component.onCompleted: refresh()
    onEntryChanged: {
        commandFilter.text = "";
        allCommands = false;
        skipped = [];
        said = "";
        refresh();
    }

    // The feature's tile, name and purpose in the middle, its switch at the top right.
    Item {
        width: parent.width
        height: about.implicitHeight + Tokens.padLarge

        Column {
            id: about

            width: parent.width
            spacing: Tokens.padSmall

            IconTile {
                anchors.horizontalCenter: parent.horizontalCenter
                size: 54
                icon: detail.entry.icon
                tint: detail.entry.tint
            }
            Text {
                width: parent.width
                topPadding: Tokens.space
                horizontalAlignment: Text.AlignHCenter
                text: detail.entry.name
                color: Tokens.text
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textTitle
                font.weight: Font.Bold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Rectangle {
                visible: detail.entry.beta === true
                anchors.horizontalCenter: parent.horizontalCenter
                width: betaText.implicitWidth + 2 * Tokens.padSmall
                height: betaText.implicitHeight + Tokens.space
                radius: height / 2
                color: Tokens.selected

                Text {
                    id: betaText

                    anchors.centerIn: parent
                    text: qsTr("New")
                    color: Tokens.text
                    font.pointSize: Tokens.textHint
                    font.weight: Font.Medium
                }
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: detail.entry.description
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textBody
            }
        }
        Toggle {
            anchors.right: parent.right
            width: 54
            height: 26
            checked: Preferences[detail.entry.setting]
            label: qsTr("Turn on %1").arg(detail.entry.name)
            onToggled: value => detail.turn(value)
        }
    }
    TextButton {
        visible: !Preferences[detail.entry.setting]
        anchors.horizontalCenter: parent.horizontalCenter
        height: 38
        primary: true
        text: qsTr("Turn on %1").arg(detail.entry.name)
        onClicked: detail.turn(true)
    }

    Repeater {
        model: detail.entry.programs ?? []

        MissingProgram {
            required property var modelData

            width: detail.width
            program: modelData[0]
            purpose: modelData[1]
        }
    }

    Notice {
        visible: detail.entry.companion === true && Preferences[detail.entry.setting] && !detail.backend.companionRuns
        text: detail.said !== "" ? detail.said : qsTr("This needs Daylayer's GNOME extension, which is not running. Without it, some or all of the feature does nothing.")

        TextButton {
            primary: true
            text: qsTr("Turn it on")
            label: qsTr("Turn on Daylayer's GNOME extension")
            onClicked: detail.said = detail.backend.turnOnCompanion()
        }
    }
    Card {
        visible: DesktopExtras.hasTray && DesktopExtras.barIcons.includes(detail.entry.id)
        width: parent.width

        SettingRow {
            id: barRow

            readonly property var chosen: Preferences.barIcons.split(" ").filter(id => id !== "")

            icon: "monitor"
            title: qsTr("Icon in the top bar")
            description: qsTr("Its own icon with a small menu, while %1 is on.").arg(detail.entry.name)

            Toggle {
                checked: barRow.chosen.includes(detail.entry.id)
                label: qsTr("Icon in the top bar for %1").arg(detail.entry.name)
                onToggled: value => {
                    const others = barRow.chosen.filter(id => id !== detail.entry.id);
                    Preferences.barIcons = (value ? [...others, detail.entry.id] : others).join(" ");
                    DesktopExtras.changed();
                }
            }
        }
    }
    ShortcutCard {
        visible: (detail.entry.shortcut ?? "") !== ""
        backend: detail.backend
        shortcut: detail.entry.shortcut ?? ""
    }
    SectionHeader {
        text: qsTr("Settings")
    }
    Loader {
        visible: detail.settingsPage !== null
        width: parent.width
        sourceComponent: detail.settingsPage
    }
    Card {
        visible: detail.settingsPage === null
        width: parent.width

        Text {
            width: parent.width
            text: qsTr("It has no settings of its own. The switch at the top turns it on and off; it has no commands in the palette while it is off.")
            color: Tokens.text
            wrapMode: Text.WordWrap
            font.pointSize: Tokens.textBody
        }
    }
    SectionHeader {
        text: qsTr("How to use it")
    }
    // Pictures and short videos (GIF or WebP), side by side; wider than the page, they scroll.
    Flickable {
        visible: detail.entry.pictures.length > 0
        width: parent.width
        height: 280
        contentWidth: pictures.width
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        Row {
            id: pictures

            height: parent.height
            spacing: Tokens.padMedium

            Repeater {
                model: detail.entry.pictures

                Rectangle {
                    id: frame

                    required property string modelData
                    readonly property url source: ExtensionCatalog.pictures + modelData
                    readonly property bool moving: /\.(gif|webp)$/i.test(modelData)

                    height: pictures.height
                    width: height * 720 / 508 // The palette's own shape, as in the guide.
                    radius: Tokens.radiusCard
                    color: Tokens.side
                    border.color: Tokens.border

                    Image {
                        anchors.fill: parent
                        anchors.margins: 1
                        visible: !frame.moving
                        source: frame.moving ? "" : frame.source
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        smooth: true
                        Accessible.role: Accessible.Graphic
                        Accessible.name: qsTr("A picture of %1").arg(detail.entry.name)
                    }
                    AnimatedImage {
                        anchors.fill: parent
                        anchors.margins: 1
                        visible: frame.moving
                        source: frame.moving ? frame.source : ""
                        fillMode: Image.PreserveAspectFit
                        Accessible.role: Accessible.Animation
                        Accessible.name: qsTr("A short video of %1").arg(detail.entry.name)
                    }
                }
            }
        }
    }

    FeatureUses {
        folds: true
        entry: detail.entry
        backend: detail.backend
    }

    SectionHeader {
        visible: detail.commands.length > 0
        text: qsTr("Commands")
    }
    Card {
        visible: (detail.entry.keys ?? []).length > 0 && detail.commands.length > 0
        width: parent.width

        SettingRow {
            icon: "keyboard"
            title: qsTr("Ready-made shortcuts")
            description: detail.entry.keysText ?? ""

            TextButton {
                text: qsTr("Add them")
                onClicked: {
                    detail.skipped = detail.entry.keys.filter(([id, keys]) => detail.commands.some(command => command.id === id && command.keys === "") && detail.backend.keyClash(id, keys).text).map(([id, keys]) => [keys, detail.commands.find(command => command.id === id).title]);
                    for (const [id, keys] of detail.freeKeys())
                        detail.backend.palette.setKeys(id, keys);
                    detail.refresh();
                }
            }
        }
    }
    Notice {
        visible: detail.skipped.length > 0
        text: qsTr("Not added, as something else uses the keys: %1. Choose others in the list below.").arg(detail.skipped.map(([keys, title]) => title + " (" + keys + ")").join(", "))
    }
    TextButton {
        visible: detail.commands.length > 12 && !detail.allCommands
        text: qsTr("Show all %1 commands").arg(detail.commands.length)
        onClicked: detail.allCommands = true
    }
    TextArea {
        id: commandFilter

        visible: detail.commands.length > 12 && detail.allCommands
        width: parent.width
        singleLine: true
        label: qsTr("Search these commands")
    }
    CommandTable {
        visible: detail.commands.length > 0 && (detail.commands.length <= 12 || detail.allCommands)
        width: parent.width
        backend: detail.backend
        commands: detail.commands.filter(command => command.title.toLowerCase().includes(commandFilter.text.trim().toLowerCase()))
        onChanged: detail.refresh()
    }
    Timer {
        id: commandsLater

        interval: 1200 // After DesktopExtras.changed(), which waits a second.
        onTriggered: detail.refresh()
    }
    SectionHeader {
        text: qsTr("Good to know")
    }
    Card {
        id: goodToKnow

        // Always: whether it goes online matters for each feature.
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                visible: detail.entry.needs !== "" && !detail.complete
                icon: "layers"
                title: qsTr("Needs")
                description: detail.entry.needs
            }
            SettingRow {
                icon: "link"
                title: qsTr("Goes online")
                description: detail.entry.online !== "" ? detail.entry.online : qsTr("Never. It works on this computer only.")
            }
            Repeater {
                model: detail.entry.limits

                SettingRow {
                    required property string modelData

                    icon: "info"
                    title: qsTr("Known limit")
                    description: modelData
                }
            }
            SettingRow {
                visible: detail.entry.beta === true
                icon: "pen"
                title: qsTr("This feature is new")
                description: qsTr("Tell us when something does not work. It opens the project's page in your browser.")

                TextButton {
                    text: qsTr("Report a problem")
                    onClicked: detail.backend.reportProblem()
                }
            }
        }
    }
}
