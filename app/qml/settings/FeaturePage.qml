// SPDX-License-Identifier: GPL-3.0-or-later
// One feature's page: its tile, name, purpose and switch, its settings (`settingsPage`, if it has
// any), its commands, and how to use it (FeatureInfo). `entry` is an ExtensionCatalog entry.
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
    property string said // After turning the GNOME extension on.
    readonly property bool on: Preferences[entry.setting]

    function refresh() {
        commands = on ? backend.commandsOf(entry.id) : [];
    }
    function turn(value: bool): void {
        Preferences[entry.setting] = value;
        DesktopExtras.changed(); // Its icon in the top bar.
    }
    // Those of the entry's ready keys whose commands have none.
    function readyKeys(): var {
        return (entry.keys ?? []).filter(([id, keys]) => commands.some(command => command.id === id && command.keys === ""));
    }

    spacing: Tokens.padMedium
    Component.onCompleted: refresh()
    onOnChanged: commandsLater.restart() // The palette lists its commands a moment later.
    onEntryChanged: {
        commandFilter.text = "";
        commandTable.all = false;
        skipped = [];
        said = "";
        refresh();
    }

    Column {
        width: parent.width
        spacing: Tokens.padSmall
        bottomPadding: Tokens.padLarge

        Item {
            width: parent.width
            height: 60

            IconTile {
                anchors.horizontalCenter: parent.horizontalCenter
                size: 60
                icon: detail.entry.icon
                tint: detail.entry.tint
            }
            Toggle {
                anchors.right: parent.right
                checked: detail.on
                label: qsTr("Turn on %1").arg(detail.entry.name)
                onToggled: value => detail.turn(value)
            }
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
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width, 460)
            horizontalAlignment: Text.AlignHCenter
            text: detail.entry.description
            color: Tokens.muted
            wrapMode: Text.WordWrap
            font.pointSize: Tokens.textBody
        }
        TextButton {
            visible: !detail.on
            anchors.horizontalCenter: parent.horizontalCenter
            primary: true
            text: qsTr("Turn on %1").arg(detail.entry.name)
            onClicked: detail.turn(true)
        }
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
        visible: detail.entry.companion === true && detail.on && !detail.backend.companionRuns
        text: detail.said !== "" ? detail.said : qsTr("This needs Daylayer's GNOME extension, which is not running. Without it, some or all of the feature does nothing.")

        TextButton {
            primary: true
            text: qsTr("Turn it on")
            label: qsTr("Turn on Daylayer's GNOME extension")
            onClicked: detail.said = detail.backend.turnOnCompanion()
        }
    }
    Loader {
        id: settingsLoader

        readonly property var page: item

        visible: detail.settingsPage !== null
        width: parent.width
        sourceComponent: detail.settingsPage
    }
    SectionHeader {
        visible: barRow.visible || keysRow.visible
        text: qsTr("Open it quickly")
    }
    Card {
        visible: barRow.visible || keysRow.visible
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                id: barRow

                readonly property var chosen: Preferences.barIcons.split(" ").filter(id => id !== "")

                visible: DesktopExtras.hasTray && DesktopExtras.barIcons.includes(detail.entry.id)
                title: qsTr("Show in the top bar")
                description: qsTr("Its own icon with a small menu.")

                Toggle {
                    checked: barRow.chosen.includes(detail.entry.id)
                    label: qsTr("Show %1 in the top bar").arg(detail.entry.name)
                    onToggled: value => {
                        const others = barRow.chosen.filter(id => id !== detail.entry.id);
                        Preferences.barIcons = (value ? [...others, detail.entry.id] : others).join(" ");
                        DesktopExtras.changed();
                    }
                }
            }
            // With the companion, its command below has the keys.
            ShortcutRow {
                id: keysRow

                visible: (detail.entry.shortcut ?? "") !== "" && !detail.backend.ownsShortcuts
                backend: detail.backend
                shortcut: detail.entry.shortcut ?? ""
            }
        }
    }

    Item {
        visible: detail.commands.length > 0
        width: parent.width
        height: Math.max(heading.implicitHeight, commandFilter.height)

        SectionHeader {
            id: heading

            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Commands")
        }
        TextArea {
            id: commandFilter

            anchors.right: parent.right
            implicitWidth: 200
            singleLine: true
            label: qsTr("Search…")
        }
    }
    Card {
        visible: detail.commands.length > 0 && detail.readyKeys().length > 0
        width: parent.width

        SettingRow {
            title: qsTr("Suggested hotkeys")
            description: detail.skipped.length > 0 ? qsTr("Not added, as something else uses the keys: %1. Choose others in the list below.").arg(detail.skipped.join(", ")) : (detail.entry.keysText ?? "")

            TextButton {
                text: qsTr("Add all")
                onClicked: {
                    const taken = [];
                    for (const [id, keys] of detail.readyKeys()) {
                        if (detail.backend.keyClash(id, keys).text)
                            taken.push(detail.commands.find(command => command.id === id).title + " (" + keys + ")");
                        else
                            detail.backend.palette.setKeys(id, keys);
                    }
                    detail.skipped = taken;
                    detail.refresh();
                }
            }
        }
    }
    CommandTable {
        id: commandTable

        most: 8
        // A settings page may have settings of single commands.
        options: settingsLoader.page?.optionsFor?.(detail.commands) ?? ({})
        visible: detail.commands.length > 0
        width: parent.width
        backend: detail.backend
        commands: {
            const words = commandFilter.text.trim().toLowerCase();
            return detail.commands.filter(command => (command.title + " " + command.alias).toLowerCase().includes(words));
        }
        onChanged: detail.refresh()
    }
    FeatureInfo {
        width: parent.width
        entry: detail.entry
        backend: detail.backend
    }

    Connections {
        function onCommandsEdited() {
            commandsLater.restart();
        }

        target: settingsLoader.item
        ignoreUnknownSignals: true
    }
    Timer {
        id: commandsLater

        interval: 1200 // After DesktopExtras.changed(), which waits a second.
        onTriggered: detail.refresh()
    }
}
