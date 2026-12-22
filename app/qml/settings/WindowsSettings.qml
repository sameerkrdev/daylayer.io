// SPDX-License-Identifier: GPL-3.0-or-later
// The Windows feature's settings: dragging windows into place, keys, layouts and workspaces. The
// first card has what most people need; the rest is under "More".
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property TilingBackend tiling: backend.tiling
    readonly property bool started: Preferences.windowsSnapEdges || Preferences.windowsSnapCtrl || tiling.defaultKeys
    readonly property var takenKeys: {
        if (!backend.ownsShortcuts || backend.takenShortcuts.length === 0)
            return [];
        return backend.commandsOf("windows").filter(command => backend.takenShortcuts.includes(command.id)).map(command => command.keys);
    }
    readonly property bool byMouse: Preferences.windowsSnapEdges && Preferences.windowsSnapCtrl && Preferences.windowsSnapBar && Preferences.windowsSnapSides && Preferences.windowsFill && Preferences.windowsNeighbours && Preferences.windowsTitleMenu && Preferences.windowsTopBar
    readonly property string holdKeyName: ({
            alt: "Alt",
            super: "Super"
        })[Preferences.windowsHoldKey] ?? "Ctrl"
    property bool more: false
    property bool asksKeys: false // Whether to forget the user's keys.
    property string said // What the last action answered.

    function snap(on: bool): void {
        Preferences.windowsSnapEdges = on;
        Preferences.windowsSnapCtrl = on;
        Preferences.windowsSnapBar = on;
        Preferences.windowsSnapSides = on;
        Preferences.windowsFill = on;
        Preferences.windowsNeighbours = on;
        Preferences.windowsTitleMenu = on;
        Preferences.windowsTopBar = on;
    }

    spacing: Tokens.padMedium
    Component.onCompleted: tiling.look()

    Connections {
        target: page.tiling
        function onImported(message: string): void {
            page.said = message;
        }
    }

    Notice {
        visible: page.tiling.missing !== ""
        text: page.tiling.missing
    }
    Notice {
        visible: page.tiling.other !== "" && page.started && !Preferences.windowsKeepBoth
        text: qsTr("%1 also places windows. Use one of them, or windows may move twice. “Use Daylayer” turns it off; you can turn it on again in GNOME's Extensions.").arg(page.tiling.other)

        TextButton {
            primary: true
            text: qsTr("Use Daylayer")
            label: qsTr("Use Daylayer: turns %1 off. You can turn it on again in GNOME's Extensions").arg(page.tiling.other)
            onClicked: page.tiling.turnOffOther()
        }
        TextButton {
            text: qsTr("Keep both")
            onClicked: Preferences.windowsKeepBoth = true
        }
    }
    // The first time.
    Card {
        visible: !page.started && page.tiling.missing === ""
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            Text {
                text: qsTr("Keep your windows in order")
                color: Tokens.text
                font.pointSize: 14
                font.weight: Font.DemiBold
            }
            Text {
                width: parent.width
                text: qsTr("Drag a window to an edge, or press Super+Z. Hold Ctrl while dragging to see all your places.")
                color: Tokens.muted
                wrapMode: Text.Wrap
                font.pointSize: Tokens.textBody
            }
            Text {
                width: parent.width
                text: qsTr("Use Daylayer's window shortcuts? You can change each one later.")
                color: Tokens.text
                wrapMode: Text.Wrap
                font.pointSize: Tokens.textBody
            }
            Row {
                spacing: Tokens.padSmall

                TextButton {
                    primary: true
                    text: qsTr("Use shortcuts")
                    onClicked: {
                        page.snap(true);
                        page.said = page.tiling.setDefaultKeys(true);
                    }
                }
                TextButton {
                    text: qsTr("Only the mouse")
                    onClicked: page.snap(true)
                }
            }
        }
    }
    Notice {
        visible: page.said !== ""
        text: page.said
    }
    Repeater {
        model: page.takenKeys

        Notice {
            required property string modelData

            text: qsTr("Something else already uses %1. Choose another shortcut on the Shortcuts page.").arg(modelData.replace("Meta", "Super"))
        }
    }

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "mouse"
                title: qsTr("Arrange windows by mouse")
                description: qsTr("All of it at once: places at every side of the screen while you drag, your layout with %1, other windows for the free places, neighbours that change together, title bar menus and the icon in the top bar. Each has its own switch here or under “More”.").arg(page.holdKeyName)

                Toggle {
                    checked: page.byMouse
                    label: qsTr("Arrange windows by mouse")
                    onToggled: value => page.snap(value)
                }
            }
            SettingRow {
                icon: "grid"
                title: qsTr("Snap windows when I drag them to an edge")
                description: qsTr("Sides make halves, corners quarters, the top maximises. GNOME's own edge snapping rests while this is on.")

                Toggle {
                    checked: Preferences.windowsSnapEdges
                    label: qsTr("Snap windows when I drag them to an edge")
                    onToggled: value => Preferences.windowsSnapEdges = value
                }
            }
            SettingRow {
                icon: "layers"
                title: qsTr("Show my layout when I hold %1").arg(page.holdKeyName)
                description: qsTr("While dragging a window. The right mouse button does the same; Alt as well takes more places at once.")

                Toggle {
                    checked: Preferences.windowsSnapCtrl
                    label: qsTr("Show my layout when I hold %1").arg(page.holdKeyName)
                    onToggled: value => Preferences.windowsSnapCtrl = value
                }
            }
            SettingRow {
                icon: "plus"
                title: qsTr("Offer other windows for the free space")
                description: qsTr("After you placed one by dragging, the free places show your other windows. Click one, or Esc.")

                Toggle {
                    checked: Preferences.windowsFill
                    label: qsTr("Offer other windows for the free space")
                    onToggled: value => Preferences.windowsFill = value
                }
            }
            SettingRow {
                icon: "swap"
                title: qsTr("Resize neighbours together")
                description: qsTr("Drag the line between two windows that Daylayer placed, and both change.")

                Toggle {
                    checked: Preferences.windowsNeighbours
                    label: qsTr("Resize neighbours together")
                    onToggled: value => Preferences.windowsNeighbours = value
                }
            }
            SettingRow {
                icon: "grid"
                title: qsTr("Gap between windows")
                description: qsTr("Pixels around tiled windows and between them. 0 for none.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.windowsGap
                    from: 0
                    to: 64
                    stepSize: 2
                    suffix: " px"
                    label: qsTr("Gap between windows")
                    onMoved: value => Preferences.windowsGap = value
                }
            }
            SettingRow {
                icon: "keyboard"
                title: qsTr("Daylayer's shortcuts")
                description: qsTr("Super+Ctrl with the arrows, U I J K, W E R and more, Super+Z for the layouts, and Super+W with a second key for the rest. Off removes them again. Change or clear each one under Commands on this page.")

                Toggle {
                    checked: page.tiling.defaultKeys
                    label: qsTr("Daylayer's shortcuts")
                    onToggled: value => page.said = page.tiling.setDefaultKeys(value)
                }
            }
            SettingRow {
                icon: "undo"
                title: qsTr("Back to the first keys")
                description: page.asksKeys ? qsTr("The keys you gave to window commands yourself are forgotten. Those of your own commands and workspaces stay.") : qsTr("Daylayer's shortcuts if they are on, otherwise none.")

                Row {
                    spacing: Tokens.padSmall

                    TextButton {
                        visible: page.asksKeys
                        text: qsTr("Cancel")
                        onClicked: page.asksKeys = false
                    }
                    TextButton {
                        text: page.asksKeys ? qsTr("Forget my keys") : qsTr("Back to the first ones")
                        onClicked: {
                            if (page.asksKeys)
                                page.said = page.tiling.resetKeys();
                            page.asksKeys = !page.asksKeys;
                        }
                    }
                }
            }
            SettingRow {
                icon: "close"
                title: qsTr("Apps to leave alone")
                description: qsTr("One app per line, by its name or its id. Dragging and automatic tiling skip them.")
            }
            TextArea {
                width: parent.width
                implicitHeight: 72
                monospace: true
                label: qsTr("Apps to leave alone")
                text: Preferences.windowsLeftAlone
                onEdited: text => Preferences.windowsLeftAlone = text
            }
        }
    }

    SectionHeader {
        text: qsTr("Layouts")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Text {
                visible: !page.tiling.layouts.some(layout => layout.own)
                text: qsTr("No layouts of your own yet. Start from one of these.")
                color: Tokens.muted
                font.pointSize: Tokens.textBody
            }
            Flow {
                width: parent.width
                spacing: Tokens.padMedium

                Repeater {
                    model: page.tiling.layouts

                    Column {
                        id: layout

                        required property var modelData

                        width: 120
                        spacing: Tokens.space

                        ZonePicture {
                            zones: layout.modelData.zones
                            framed: page.tiling.screens.some(screen => screen.layout === layout.modelData.id)
                            label: layout.modelData.name
                        }
                        Text {
                            width: parent.width
                            text: layout.modelData.name
                            textFormat: Text.PlainText
                            color: Tokens.text
                            elide: Text.ElideRight
                            horizontalAlignment: Text.AlignHCenter
                            font.pointSize: Tokens.textHint
                        }
                        Row {
                            anchors.horizontalCenter: parent.horizontalCenter
                            spacing: Tokens.space

                            IconButton {
                                icon: layout.modelData.own ? "pen" : "duplicate"
                                label: layout.modelData.own ? qsTr("Edit %1").arg(layout.modelData.name) : qsTr("Make my own from %1").arg(layout.modelData.name)
                                onActivated: page.tiling.editLayout(layout.modelData.id)
                            }
                            IconButton {
                                visible: layout.modelData.own
                                icon: "trash"
                                label: qsTr("Delete %1").arg(layout.modelData.name)
                                onActivated: page.said = page.tiling.deleteLayout(layout.modelData.id)
                            }
                        }
                    }
                }
            }
            Row {
                spacing: Tokens.padSmall

                TextButton {
                    icon: "plus"
                    text: qsTr("New layout")
                    onClicked: page.tiling.editLayout("", true)
                }
                TextButton {
                    text: qsTr("Import…")
                    label: qsTr("Import layouts from a file")
                    onClicked: page.tiling.importLayouts()
                }
                TextButton {
                    visible: page.tiling.layouts.some(layout => layout.own)
                    text: qsTr("Export")
                    label: qsTr("Export my layouts to a file in Downloads")
                    onClicked: {
                        const done = page.tiling.exportLayouts();
                        page.said = done.error ?? qsTr("Saved as %1").arg(done.path);
                    }
                }
            }
            SettingRow {
                icon: "layers"
                title: qsTr("Another layout for each desktop")
                description: qsTr("Then the icon in the top bar chooses the layout for the desktop you see, and the lists below for all of them.")

                Toggle {
                    checked: Preferences.windowsPerDesktop
                    label: qsTr("Another layout for each desktop")
                    onToggled: value => Preferences.windowsPerDesktop = value
                }
            }
            Repeater {
                model: page.tiling.screens

                Item {
                    id: screenRow

                    required property var modelData

                    width: parent?.width ?? 0
                    height: 30 + (layoutList.open ? 260 : 0)

                    Text {
                        height: 30
                        verticalAlignment: Text.AlignVCenter
                        text: qsTr("On %1").arg(screenRow.modelData.name)
                        textFormat: Text.PlainText
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                    }
                    PickList {
                        id: layoutList

                        anchors.right: parent.right
                        title: qsTr("Layout on %1").arg(screenRow.modelData.name)
                        options: page.tiling.layouts.map(one => ({
                                    value: one.id,
                                    label: one.name
                                }))
                        current: screenRow.modelData.layout
                        onChosen: value => page.said = page.tiling.useLayout(screenRow.modelData.key, value)
                    }
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Workspaces")
    }
    Card {
        width: parent.width

        Item {
            width: parent.width
            height: 30

            Text {
                anchors.left: parent.left
                anchors.right: saveOpen.left
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Open the apps you use together, then save them here.")
                color: Tokens.muted
                elide: Text.ElideRight
                font.pointSize: Tokens.textBody
            }
            TextButton {
                id: saveOpen

                anchors.right: parent.right
                primary: true
                text: qsTr("Save what's open")
                onClicked: page.backend.tryInPalette("Save what's open")
            }
        }
    }
    Repeater {
        model: page.tiling.workspaces

        WorkspaceCard {
            required property var modelData

            width: page.width
            workspace: modelData
            backend: page.backend
        }
    }

    TextButton {
        text: page.more ? qsTr("Less") : qsTr("More")
        onClicked: page.more = !page.more
    }
    Card {
        visible: page.more
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "toFront"
                title: qsTr("Layouts at the top while dragging")
                description: qsTr("Drag a window near the top edge and drop it on a place in a small picture. Needs one of the two switches above.")

                Toggle {
                    checked: Preferences.windowsSnapBar
                    label: qsTr("Layouts at the top while dragging")
                    onToggled: value => Preferences.windowsSnapBar = value
                }
            }
            SettingRow {
                icon: "select"
                title: qsTr("Places at the other sides while dragging")
                description: qsTr("Near the left, right or bottom edge a small strip shows what fits there. Needs one of the two switches above.")

                Toggle {
                    checked: Preferences.windowsSnapSides
                    label: qsTr("Places at the other sides while dragging")
                    onToggled: value => Preferences.windowsSnapSides = value
                }
            }
            SettingRow {
                icon: "move"
                title: qsTr("How near an edge")
                description: qsTr("Pixels from the edge where the layouts and strips come.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.windowsNear
                    from: 10
                    to: 200
                    stepSize: 10
                    suffix: " px"
                    label: qsTr("How near an edge")
                    onMoved: value => Preferences.windowsNear = value
                }
            }
            SettingRow {
                icon: "keyboard"
                title: qsTr("Key that shows my layout")
                description: qsTr("Held while you drag. GNOME uses Super with the mouse for moving windows too.")

                Segmented {
                    options: [
                        {
                            value: "ctrl",
                            label: "Ctrl"
                        },
                        {
                            value: "alt",
                            label: "Alt"
                        },
                        {
                            value: "super",
                            label: "Super"
                        }
                    ]
                    current: Preferences.windowsHoldKey
                    onChosen: value => Preferences.windowsHoldKey = value
                }
            }
            SettingRow {
                icon: "bullets"
                title: qsTr("Places in the title bar's menu")
                description: qsTr("Right-click a title bar: best free place, leftmost, rightmost, and the layouts to click.")

                Toggle {
                    checked: Preferences.windowsTitleMenu
                    label: qsTr("Places in the title bar's menu")
                    onToggled: value => Preferences.windowsTitleMenu = value
                }
            }
            SettingRow {
                icon: "horizontal"
                title: qsTr("Layouts in the top bar")
                description: qsTr("An icon in GNOME's top bar to choose, make and edit layouts, and for automatic tiling.")

                Toggle {
                    checked: Preferences.windowsTopBar
                    label: qsTr("Layouts in the top bar")
                    onToggled: value => Preferences.windowsTopBar = value
                }
            }
            SettingRow {
                icon: "keyboard"
                title: qsTr("Super with the arrows goes through my places")
                description: qsTr("These are GNOME's keys for halves and maximising; they are GNOME's again when this is off.")

                Toggle {
                    checked: Preferences.windowsArrows
                    label: qsTr("Super with the arrows goes through my places")
                    onToggled: value => Preferences.windowsArrows = value
                }
            }
            SettingRow {
                icon: "frame"
                title: qsTr("Gap at the screen's edges too")
                description: qsTr("Off keeps the gap only between windows.")

                Toggle {
                    checked: Preferences.windowsGapEdges
                    label: qsTr("Gap at the screen's edges too")
                    onToggled: value => Preferences.windowsGapEdges = value
                }
            }
            SettingRow {
                icon: "grid"
                title: qsTr("Halves change size when run again")
                description: qsTr("Left half run again makes the window two thirds wide, then one third, then a half again.")

                Toggle {
                    checked: Preferences.windowsCycleHalves
                    label: qsTr("Halves change size when run again")
                    onToggled: value => Preferences.windowsCycleHalves = value
                }
            }
            SettingRow {
                icon: "box"
                title: qsTr("Border around the window in use")
                description: qsTr("Not around maximised windows or full screen.")

                Toggle {
                    checked: Preferences.windowsBorder
                    label: qsTr("Border around the window in use")
                    onToggled: value => Preferences.windowsBorder = value
                }
            }
            SettingRow {
                visible: Preferences.windowsBorder
                icon: "line"
                title: qsTr("Width of the border")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.windowsBorderWidth
                    from: 1
                    to: 12
                    suffix: " px"
                    label: qsTr("Width of the border")
                    onMoved: value => Preferences.windowsBorderWidth = value
                }
            }
            SettingRow {
                visible: Preferences.windowsBorder
                icon: "accent"
                title: qsTr("Colour of the border")
                description: qsTr("Such as #0A84FF. Empty for the colour of your theme.")

                TextArea {
                    width: 120
                    height: 32
                    singleLine: true
                    label: qsTr("Colour of the border")
                    text: Preferences.windowsBorderColor
                    onEdited: text => {
                        const color = text.trim();
                        if (color === "" || /^#[0-9a-f]{6}$/i.test(color))
                            Preferences.windowsBorderColor = color;
                    }
                }
            }
            SettingRow {
                visible: Preferences.windowsBorder
                icon: "box"
                title: qsTr("Round the border's corners as the window's")
                description: qsTr("GNOME does not say how round a window is, so this is a good guess. Turn it off to choose.")

                Row {
                    spacing: Tokens.padSmall

                    Stepper {
                        visible: Preferences.windowsBorderRadius >= 0
                        bordered: true
                        editable: true
                        value: Preferences.windowsBorderRadius
                        from: 0
                        to: 40
                        suffix: " px"
                        label: qsTr("Roundness of the border")
                        onMoved: value => Preferences.windowsBorderRadius = value
                    }
                    Toggle {
                        checked: Preferences.windowsBorderRadius < 0
                        label: qsTr("Round the border's corners as the window's")
                        onToggled: value => Preferences.windowsBorderRadius = value ? -1 : 12
                    }
                }
            }
            SettingRow {
                icon: "monitor"
                title: qsTr("Put windows back when a screen returns")
                description: qsTr("When a screen is plugged in again, its windows go back to where they were on it.")

                Toggle {
                    checked: Preferences.windowsReturn
                    label: qsTr("Put windows back when a screen returns")
                    onToggled: value => Preferences.windowsReturn = value
                }
            }
            SettingRow {
                icon: "sliders"
                title: qsTr("Tile all windows by themselves")
                description: qsTr("The first window gets one half, the others share the other half. Dragging one onto another swaps them.")

                Toggle {
                    checked: Preferences.windowsAutomatic
                    label: qsTr("Tile all windows by themselves")
                    onToggled: value => Preferences.windowsAutomatic = value
                }
            }
            SettingRow {
                icon: "undo"
                title: qsTr("Offer my windows after login")
                description: qsTr("Saves which apps are open and where, on this computer only, and asks at the next login. Not what was typed in them.")

                Toggle {
                    checked: Preferences.windowsSession
                    label: qsTr("Offer my windows after login")
                    onToggled: value => Preferences.windowsSession = value
                }
            }
            SettingRow {
                icon: "link"
                title: qsTr("Rules for apps")
                description: qsTr("One per line, such as “Firefox: place 2” or “Files: desktop 3, place 1”. They count when the app opens a window.")
            }
            TextArea {
                width: parent.width
                implicitHeight: 72
                monospace: true
                label: qsTr("Rules for apps")
                text: Preferences.windowsRules
                onEdited: text => Preferences.windowsRules = text
            }
        }
    }
}
