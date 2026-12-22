// SPDX-License-Identifier: GPL-3.0-or-later
// One feature's page, everything about it in one place: its switch, pictures, how to use it, what
// to know, its keys and its settings (`settingsPage`, if it has any). `entry` is an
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

    function refresh() {
        commands = Preferences[entry.setting] ? backend.commandsOf(entry.id) : [];
    }
    // Those of the entry's ready keys that are free, for commands without any.
    function freeKeys(): var {
        return (entry.keys ?? []).filter(([id, keys]) => commands.some(command => command.id === id && command.keys === "") && !backend.keyClash(id, keys).text);
    }

    spacing: Tokens.padMedium
    Component.onCompleted: refresh()
    onEntryChanged: refresh()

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
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: detail.entry.description
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textBody
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: [qsTr("Built into Daylayer"), "GPL-3.0-or-later", detail.entry.system ? qsTr("On at first") : qsTr("Off at first")].join("  ·  ")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
        }
        Toggle {
            anchors.right: parent.right
            width: 54
            height: 26
            checked: Preferences[detail.entry.setting]
            label: qsTr("Turn on %1").arg(detail.entry.name)
            onToggled: value => {
                Preferences[detail.entry.setting] = value;
                DesktopExtras.changed(); // Its icon in the top bar.
                // The palette lists its commands a moment later.
                commandsLater.restart();
            }
        }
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

    SectionHeader {
        text: qsTr("How to use it")
    }
    FeatureUses {
        entry: detail.entry
        backend: detail.backend
    }

    SectionHeader {
        visible: goodToKnow.visible
        text: qsTr("Good to know")
    }
    Card {
        id: goodToKnow

        visible: detail.entry.needs !== "" || detail.entry.online !== "" || detail.entry.limits.length > 0
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                visible: detail.entry.needs !== ""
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

                    icon: "check"
                    title: qsTr("Not tested yet")
                    description: modelData
                }
            }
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
                    for (const [id, keys] of detail.freeKeys())
                        detail.backend.palette.setKeys(id, keys);
                    detail.refresh();
                }
            }
        }
    }
    TextArea {
        id: commandFilter

        visible: detail.commands.length > 12
        width: parent.width
        singleLine: true
        label: qsTr("Search these commands")
    }
    CommandTable {
        visible: detail.commands.length > 0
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
}
