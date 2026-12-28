// SPDX-License-Identifier: GPL-3.0-or-later
// The Windows feature's settings: the gaps, what a half does when it is run again, the keys of
// other window managers, and the user's own window commands and sets of apps, made in dialogs.
// Everything about arranging by mouse is on a page of its own (ArrangeSettings).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property TilingBackend tiling: backend.tiling
    property int preset: -1 // Chosen, but not yet set.
    property string deleting // The id of what is asked about.
    property string said // What the last action answered.
    signal opened(string page)
    signal commandsEdited

    // For the command table below the page.
    function optionsFor(commands: var): var {
        return {
            "window.quit-all": quitOptions,
            "window.quit-others": quitOptions
        };
    }
    function closeDialog(): void {
        tiling.wanted = {};
        commandsEdited();
    }

    spacing: Tokens.padMedium
    Component.onCompleted: tiling.look()

    Component {
        id: quitOptions

        Column {
            property string commandId

            width: parent?.width ?? 0
            spacing: Tokens.padSmall

            SettingRow {
                title: qsTr("Ask first")
                description: qsTr("Before all apps, or all others, are asked to quit.")

                Toggle {
                    checked: Preferences.quitAsks
                    label: qsTr("Ask before quitting all apps")
                    onToggled: value => {
                        Preferences.quitAsks = value;
                        DesktopExtras.changed();
                    }
                }
            }
            SettingRow {
                title: qsTr("Leave these apps open")
                description: qsTr("They stay when you quit all apps, or all others.")
            }
            AppField {
                width: parent.width
                label: qsTr("Leave these apps open")
                text: Preferences.quitLeaves
                onEdited: text => Preferences.quitLeaves = text
            }
        }
    }

    Loader {
        visible: false // The sheet is in the window; a column would keep its place.
        active: page.tiling.wanted.kind === "command"
        sourceComponent: CommandSheet {
            tiling: page.tiling
            start: page.tiling.wanted
            onClosed: page.closeDialog()
        }
    }
    Loader {
        visible: false // The sheet is in the window; a column would keep its place.
        active: page.tiling.wanted.kind === "layout"
        sourceComponent: LayoutSheet {
            tiling: page.tiling
            start: page.tiling.wanted
            onClosed: page.closeDialog()
        }
    }

    Notice {
        visible: page.backend.companionRuns && page.tiling.missing !== ""
        text: page.tiling.missing
    }
    Notice {
        visible: page.said !== ""
        text: page.said
    }

    SectionHeader {
        text: qsTr("Size and gaps")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Window gap")
                description: qsTr("Between windows.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.windowsGap
                    from: 0
                    to: 64
                    stepSize: 2
                    suffix: " px"
                    label: qsTr("Window gap")
                    onMoved: value => Preferences.windowsGap = value
                }
            }
            SettingRow {
                title: qsTr("Screen gap")
                description: Preferences.windowsScreenGap < 0 && Preferences.windowsGapEdges ? qsTr("From windows to the edge of the screen. The same as the window gap now.") : qsTr("From windows to the edge of the screen.")

                Row {
                    spacing: Tokens.padSmall

                    TextButton {
                        visible: Preferences.windowsScreenGap >= 0 || !Preferences.windowsGapEdges
                        text: qsTr("Same as windows")
                        onClicked: {
                            Preferences.windowsScreenGap = -1;
                            Preferences.windowsGapEdges = true;
                        }
                    }
                    Stepper {
                        bordered: true
                        editable: true
                        value: Preferences.windowsScreenGap >= 0 ? Preferences.windowsScreenGap : Preferences.windowsGapEdges ? Preferences.windowsGap : 0
                        from: 0
                        to: 64
                        stepSize: 2
                        suffix: " px"
                        label: qsTr("Screen gap")
                        onMoved: value => Preferences.windowsScreenGap = value
                    }
                }
            }
            SettingRow {
                title: qsTr("Cycling")
                description: qsTr("What a half does when you run it again.")

                PickList {
                    title: qsTr("Cycling")
                    options: [
                        {
                            value: "none",
                            label: qsTr("None")
                        },
                        {
                            value: "sizes",
                            label: qsTr("Cycle 1/2, 2/3 and 1/3")
                        },
                        {
                            value: "screens",
                            label: qsTr("Cycle screens")
                        }
                    ]
                    current: Preferences.windowsCycling || (Preferences.windowsCycleHalves ? "sizes" : "none")
                    onChosen: value => Preferences.windowsCycling = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Shortcuts and mouse")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Presets")
                description: page.preset < 0 ? qsTr("Use the hotkeys of another window manager.") : qsTr("Hotkeys that these commands have now are replaced.")

                Row {
                    spacing: Tokens.padSmall

                    TextButton {
                        visible: page.preset >= 0
                        text: qsTr("Cancel")
                        onClicked: page.preset = -1
                    }
                    TextButton {
                        visible: page.preset >= 0
                        primary: true
                        text: qsTr("Use the keys of %1").arg(page.tiling.presets()[page.preset] ?? "")
                        onClicked: {
                            page.said = page.tiling.setPreset(page.preset);
                            page.preset = -1;
                        }
                    }
                    PickList {
                        visible: page.preset < 0
                        title: qsTr("Presets")
                        text: qsTr("Choose")
                        options: page.tiling.presets().map((name, at) => ({
                                    value: String(at),
                                    label: name
                                }))
                        onChosen: value => page.preset = Number(value)
                    }
                }
            }
            SettingRow {
                title: qsTr("Arrange by mouse, layouts and more")
                description: qsTr("Snap to edges, your own layouts, automatic tiling, the window border and rules for apps.")

                TextButton {
                    text: qsTr("Open")
                    label: qsTr("Open the settings for arranging windows")
                    onClicked: page.opened("arrange")
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Your own commands and sets of apps")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("New command")
                description: qsTr("Your own size and place for a window.")

                IconButton {
                    icon: "plus"
                    bordered: true
                    label: qsTr("New window command")
                    onActivated: page.tiling.wanted = {
                        kind: "command"
                    }
                }
            }
            SettingRow {
                title: qsTr("New set of apps")
                description: qsTr("Opens several apps and puts each in its place.")

                IconButton {
                    icon: "plus"
                    bordered: true
                    label: qsTr("New set of apps")
                    onActivated: page.tiling.wanted = {
                        kind: "layout"
                    }
                }
            }
        }
    }

    // One of the user's own, with its picture.
    component OwnRow: SettingRow {
        id: own

        required property string commandId
        required property string name
        property string keys
        property string details
        property var zones: []
        property var icons: []
        property bool opens: false
        signal ran
        signal changed
        signal copied
        signal deleted

        title: name
        description: page.deleting === commandId ? qsTr("Delete it?") : [details, keys.replace("Meta", "Super")].filter(part => part !== "").join("  ·  ")

        Row {
            spacing: Tokens.space

            ZonePicture {
                anchors.verticalCenter: parent.verticalCenter
                width: 52
                height: 30
                zones: own.zones
                icons: own.icons
                chosen: own.zones.length === 1 ? 0 : -1
                label: qsTr("Where the windows of %1 go").arg(own.name)
            }
            TextButton {
                visible: page.deleting === own.commandId
                text: qsTr("Keep it")
                onClicked: page.deleting = ""
            }
            TextButton {
                visible: page.deleting === own.commandId
                text: qsTr("Delete")
                onClicked: {
                    page.deleting = "";
                    own.deleted();
                    page.commandsEdited();
                }
            }
            TextButton {
                visible: own.opens && page.deleting !== own.commandId
                text: qsTr("Open")
                label: qsTr("Open %1").arg(own.name)
                onClicked: own.ran()
            }
            IconButton {
                visible: page.deleting !== own.commandId
                icon: "pen"
                label: qsTr("Change %1").arg(own.name)
                onActivated: own.changed()
            }
            IconButton {
                visible: page.deleting !== own.commandId
                icon: "duplicate"
                label: qsTr("Make a copy of %1").arg(own.name)
                onActivated: own.copied()
            }
            IconButton {
                visible: page.deleting !== own.commandId
                icon: "trash"
                label: qsTr("Delete %1").arg(own.name)
                onActivated: page.deleting = own.commandId
            }
        }
    }

    Card {
        id: ownCard

        visible: page.tiling.ownCommands.length + page.tiling.workspaces.length > 0
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Repeater {
                model: page.tiling.ownCommands

                OwnRow {
                    id: ownCommand

                    required property var modelData

                    function start(old: string, name: string): var {
                        return {
                            kind: "command",
                            old: old,
                            name: name,
                            place: modelData.place
                        };
                    }

                    commandId: modelData.id
                    name: modelData.name
                    keys: modelData.keys
                    details: modelData.place
                    zones: [page.tiling.placed(modelData.place, 1920, 1080)]
                    onChanged: page.tiling.wanted = start(modelData.name, modelData.name)
                    onCopied: page.tiling.wanted = start("", qsTr("%1 copy").arg(modelData.name))
                    onDeleted: page.said = page.tiling.deleteCommand(modelData.name)
                }
            }
            Repeater {
                model: page.tiling.workspaces

                OwnRow {
                    id: ownSet

                    required property var modelData
                    readonly property var screenNames: [...new Set(modelData.windows.map(window => window.screen))]

                    function start(old: string, name: string): var {
                        return {
                            kind: "layout",
                            old: old,
                            name: name,
                            others: modelData.others,
                            windows: modelData.windows
                        };
                    }

                    commandId: modelData.id
                    name: modelData.name
                    keys: modelData.keys
                    opens: true
                    details: qsTr("%1 windows").arg(modelData.windows.length)
                    // Screens side by side.
                    zones: modelData.windows.map(window => Object.assign({}, window, {
                            x: (screenNames.indexOf(window.screen) + window.x) / screenNames.length,
                            width: window.width / screenNames.length
                        }))
                    onRan: page.said = page.tiling.openWorkspace(modelData.name)
                    onChanged: page.tiling.wanted = start(modelData.name, modelData.name)
                    onCopied: page.tiling.wanted = start("", qsTr("%1 copy").arg(modelData.name))
                    onDeleted: page.said = page.tiling.deleteWorkspace(modelData.name)
                }
            }
        }
    }
}
