// SPDX-License-Identifier: GPL-3.0-or-later
// Settings window: a left navigation with Dashboard, General and one page per module.
// Preferences are read and written through the Preferences singleton; `backend` does what QML
// cannot (desktop shortcuts, folder chooser, run at login).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property SettingsBackend backend
    property string page: "dashboard"
    property string message: ""

    readonly property var modules: [
        {
            page: "palette",
            icon: "search",
            name: qsTr("Command palette"),
            description: qsTr("Find and run any Daylayer command from the keyboard."),
            shortcut: "toggle-palette",
            setting: ""
        },
        {
            page: "screenshot",
            icon: "camera",
            name: qsTr("Screenshot"),
            description: qsTr("Select an area, mark it up, then copy or save it."),
            shortcut: "capture-screenshot",
            setting: "screenshotEnabled"
        },
        {
            page: "recording",
            icon: "film",
            name: qsTr("Screen recording"),
            description: qsTr("Record an area of the screen to an MP4 video."),
            shortcut: "capture-record",
            setting: "recordingEnabled"
        }
    ]
    readonly property var accentNames: ({
            blue: qsTr("Blue"),
            green: qsTr("Green"),
            teal: qsTr("Teal"),
            purple: qsTr("Purple"),
            pink: qsTr("Pink"),
            orange: qsTr("Orange")
        })

    function moduleFor(name) {
        return root.modules.find(m => m.page === name) || null;
    }

    // "Press <Control><Alt>space" → ["Ctrl", "Alt", "Space"].
    function keysOf(trigger) {
        if (!trigger)
            return [];
        const text = String(trigger).replace(/^Press /, "");
        const names = {
            Control: "Ctrl",
            Primary: "Ctrl",
            Alt: "Alt",
            Shift: "Shift",
            Super: "Super",
            Meta: "Meta"
        };
        const keys = (text.match(/<[^>]+>/g) || []).map(m => names[m.slice(1, -1)] || m.slice(1, -1));
        const key = text.replace(/<[^>]+>/g, "");
        if (key.length > 0)
            keys.push(key.length === 1 ? key.toUpperCase() : key.charAt(0).toUpperCase() + key.slice(1));
        return keys;
    }

    function folderLabel(path, fallback) {
        return path.length > 0 ? path : fallback;
    }

    title: qsTr("Daylayer Settings")
    width: 1040
    height: 700
    minimumWidth: 760
    minimumHeight: 480
    color: Tokens.canvas

    Connections {
        function onFolderChosen(key: string, path: string) {
            Preferences[key] = path;
        }
        function onFailed(text: string) {
            root.message = text;
        }

        target: root.backend
    }

    // Navigation.
    Rectangle {
        id: nav

        width: 248
        height: parent.height
        color: Tokens.surface

        Rectangle {
            anchors.right: parent.right
            width: 1
            height: parent.height
            color: Tokens.border
        }

        Column {
            anchors.fill: parent
            anchors.margins: Tokens.padSmall
            spacing: 2

            Row {
                height: 52
                leftPadding: Tokens.padSmall
                spacing: Tokens.padSmall

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 28
                    height: 28
                    radius: Tokens.radiusControl
                    color: Tokens.focus

                    Icon {
                        anchors.centerIn: parent
                        name: "grid"
                        color: Tokens.surface
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Daylayer Settings")
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.bold: true
                }
            }
            NavItem {
                page: "dashboard"
                icon: "grid"
                label: qsTr("Dashboard")
            }
            NavItem {
                page: "general"
                icon: "sliders"
                label: qsTr("General")
            }
            Rectangle {
                width: parent.width
                height: 1
                color: Tokens.border
            }
            Repeater {
                model: root.modules

                NavItem {
                    required property var modelData

                    page: modelData.page
                    icon: modelData.icon
                    label: modelData.name
                    dimmed: modelData.setting !== "" && !Preferences[modelData.setting]
                }
            }
        }
    }

    // Page content.
    Flickable {
        id: flick

        x: nav.width
        width: parent.width - nav.width
        height: parent.height
        contentHeight: pageColumn.implicitHeight + 2 * Tokens.padLarge * 2
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: pageColumn

            x: Tokens.padLarge * 2
            y: Tokens.padLarge * 2
            width: Math.min(flick.width - 4 * Tokens.padLarge, 900)
            spacing: Tokens.padMedium

            Text {
                text: root.page === "dashboard" ? qsTr("Dashboard") : (root.page === "general" ? qsTr("General") : (root.moduleFor(root.page) ? root.moduleFor(root.page).name : ""))
                color: Tokens.text
                font.pointSize: 24
                font.bold: true
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }

            Rectangle {
                visible: root.message !== ""
                width: parent.width
                height: messageText.implicitHeight + 2 * Tokens.padMedium
                radius: Tokens.radiusControl
                color: "transparent"
                border.color: Tokens.error

                Text {
                    id: messageText

                    anchors.fill: parent
                    anchors.margins: Tokens.padMedium
                    text: root.message
                    color: Tokens.error
                    wrapMode: Text.WordWrap
                    font.pointSize: Tokens.textBody
                }
            }

            Loader {
                width: parent.width
                sourceComponent: root.page === "dashboard" ? dashboardPage : (root.page === "general" ? generalPage : (root.page === "palette" ? palettePage : (root.page === "screenshot" ? screenshotPage : recordingPage)))
            }
        }
    }

    // Scroll position, as the window has no scroll bar of its own.
    Rectangle {
        visible: flick.visibleArea.heightRatio < 1
        x: parent.width - 6
        y: flick.visibleArea.yPosition * flick.height
        width: 4
        height: flick.visibleArea.heightRatio * flick.height
        radius: 2
        color: Tokens.muted
        opacity: 0.6
    }

    Component {
        id: dashboardPage

        Column {
            spacing: Tokens.padMedium

            SectionHeader {
                text: qsTr("Modules")
            }
            Grid {
                id: moduleGrid

                width: parent.width
                columns: width > 620 ? 2 : 1
                spacing: Tokens.padMedium

                Repeater {
                    model: root.modules

                    Card {
                        id: moduleCard

                        required property var modelData
                        readonly property bool on: modelData.setting === "" || Preferences[modelData.setting]

                        width: (moduleGrid.width - (moduleGrid.columns - 1) * moduleGrid.spacing) / moduleGrid.columns
                        clickable: true
                        Accessible.name: modelData.name
                        onClicked: root.page = modelData.page

                        Column {
                            width: parent.width
                            spacing: Tokens.padSmall

                            Item {
                                width: parent.width
                                height: 28

                                Icon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: moduleCard.modelData.icon
                                    color: Tokens.focus
                                }
                                Text {
                                    x: 30
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: moduleCard.modelData.name
                                    color: Tokens.text
                                    font.pointSize: Tokens.textBody
                                    font.bold: true
                                }
                                Toggle {
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: moduleCard.modelData.setting !== ""
                                    checked: moduleCard.on
                                    label: qsTr("Enable %1").arg(moduleCard.modelData.name)
                                    onToggled: value => Preferences[moduleCard.modelData.setting] = value
                                }
                                Text {
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: moduleCard.modelData.setting === ""
                                    text: qsTr("Always on")
                                    color: Tokens.muted
                                    font.pointSize: Tokens.textHint
                                }
                            }
                            Text {
                                width: parent.width
                                opacity: moduleCard.on ? 1 : 0.5
                                text: moduleCard.modelData.description
                                color: Tokens.muted
                                wrapMode: Text.WordWrap
                                font.pointSize: Tokens.textHint
                            }
                            KeyCombo {
                                opacity: moduleCard.on ? 1 : 0.5
                                keys: root.keysOf(root.backend.shortcuts[moduleCard.modelData.shortcut])
                            }
                        }
                    }
                }
            }
            Text {
                width: parent.width
                text: qsTr("More modules (clipboard, notes, files, system tools) will appear here as they are built.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
        }
    }

    Component {
        id: generalPage

        Column {
            spacing: Tokens.padMedium

            SectionHeader {
                text: qsTr("Appearance")
            }
            Card {
                width: parent.width

                Column {
                    width: parent.width
                    spacing: Tokens.padMedium

                    SettingRow {
                        icon: "theme"
                        title: qsTr("Theme")
                        description: qsTr("System follows the desktop's light or dark style.")

                        Segmented {
                            options: [
                                {
                                    value: "system",
                                    label: qsTr("System")
                                },
                                {
                                    value: "light",
                                    label: qsTr("Light")
                                },
                                {
                                    value: "dark",
                                    label: qsTr("Dark")
                                }
                            ]
                            current: Preferences.theme
                            onChosen: value => Preferences.theme = value
                        }
                    }
                    Divider {}
                    SettingRow {
                        icon: "accent"
                        title: qsTr("Accent colour")
                        description: qsTr("Used for buttons, selection and focus.")

                        Row {
                            spacing: Tokens.padSmall

                            Repeater {
                                model: Object.keys(Tokens.accents)

                                Rectangle {
                                    id: accentSwatch

                                    required property string modelData
                                    readonly property bool checked: Preferences.accent === modelData

                                    width: 24
                                    height: 24
                                    radius: 12
                                    color: Tokens.accents[modelData][Tokens.dark ? 1 : 0]
                                    border.color: checked ? Tokens.text : Tokens.border
                                    border.width: checked ? 3 : 1
                                    activeFocusOnTab: true
                                    Accessible.role: Accessible.RadioButton
                                    Accessible.name: root.accentNames[modelData]
                                    Accessible.checked: checked
                                    Accessible.onPressAction: Preferences.accent = modelData
                                    Keys.onSpacePressed: Preferences.accent = modelData

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: Preferences.accent = accentSwatch.modelData
                                    }
                                }
                            }
                        }
                    }
                }
            }

            SectionHeader {
                text: qsTr("Startup")
            }
            Card {
                width: parent.width

                SettingRow {
                    icon: "power"
                    title: qsTr("Run at login")
                    description: qsTr("Start Daylayer in the background when you log in, so its shortcuts work right away.")

                    Toggle {
                        checked: root.backend.runAtLogin
                        label: qsTr("Run at login")
                        onToggled: value => root.backend.runAtLogin = value
                    }
                }
            }

            SectionHeader {
                text: qsTr("About")
            }
            Card {
                width: parent.width

                SettingRow {
                    icon: "info"
                    title: qsTr("Daylayer %1").arg(root.backend.version)
                    description: qsTr("Free and open-source software under GPL-3.0-or-later. Local-first: no account, no telemetry.")
                }
            }
        }
    }

    Component {
        id: palettePage

        Column {
            spacing: Tokens.padMedium

            ShortcutCard {
                shortcut: "toggle-palette"
            }

            SectionHeader {
                text: qsTr("Search and results")
            }
            Card {
                width: parent.width

                Column {
                    width: parent.width
                    spacing: Tokens.padMedium

                    SettingRow {
                        icon: "search"
                        title: qsTr("Results shown before scrolling")
                        description: qsTr("How tall the palette grows.")

                        Spin {
                            value: Preferences.paletteRows
                            from: 4
                            to: 12
                            label: qsTr("Results shown before scrolling")
                            onMoved: value => Preferences.paletteRows = value
                        }
                    }
                    Divider {}
                    SettingRow {
                        icon: "close"
                        title: qsTr("Clear the search when the palette opens")
                        description: qsTr("When off, the last search stays and is selected.")

                        Toggle {
                            checked: Preferences.paletteClearQuery
                            label: qsTr("Clear the search when the palette opens")
                            onToggled: value => Preferences.paletteClearQuery = value
                        }
                    }
                }
            }
        }
    }

    Component {
        id: screenshotPage

        Column {
            spacing: Tokens.padMedium

            EnableCard {
                module: root.moduleFor("screenshot")
            }
            ShortcutCard {
                shortcut: "capture-screenshot"
            }

            SectionHeader {
                text: qsTr("After capture")
            }
            Card {
                width: parent.width

                Column {
                    width: parent.width
                    spacing: Tokens.padMedium

                    SettingRow {
                        icon: "clipboard"
                        title: qsTr("Copy to the clipboard")
                        description: qsTr("Paste the screenshot straight into another app.")

                        Toggle {
                            checked: Preferences.screenshotCopy
                            enabled: Preferences.screenshotSave
                            label: qsTr("Copy to the clipboard")
                            onToggled: value => Preferences.screenshotCopy = value
                        }
                    }
                    Divider {}
                    SettingRow {
                        icon: "folder"
                        title: qsTr("Save to a folder")
                        description: qsTr("Saved as PNG. At least one of copy and save stays on.")

                        Toggle {
                            checked: Preferences.screenshotSave
                            enabled: Preferences.screenshotCopy
                            label: qsTr("Save to a folder")
                            onToggled: value => Preferences.screenshotSave = value
                        }
                    }
                    FolderRow {
                        visible: Preferences.screenshotSave
                        key: "screenshotFolder"
                        path: Preferences.screenshotFolder
                        fallback: qsTr("Pictures/Screenshots (default)")
                    }
                }
            }

            SectionHeader {
                text: qsTr("Editor")
            }
            Card {
                width: parent.width

                SettingRow {
                    icon: "pen"
                    title: qsTr("Start with this tool")
                    description: qsTr("The markup tool selected when the editor opens.")

                    Segmented {
                        options: [
                            {
                                value: "",
                                label: qsTr("Select")
                            },
                            {
                                value: "pen",
                                label: qsTr("Pen")
                            },
                            {
                                value: "arrow",
                                label: qsTr("Arrow")
                            },
                            {
                                value: "box",
                                label: qsTr("Rectangle")
                            },
                            {
                                value: "text",
                                label: qsTr("Text")
                            }
                        ]
                        current: Preferences.screenshotTool
                        onChosen: value => Preferences.screenshotTool = value
                    }
                }
            }
        }
    }

    Component {
        id: recordingPage

        Column {
            spacing: Tokens.padMedium

            EnableCard {
                module: root.moduleFor("recording")
            }
            ShortcutCard {
                shortcut: "capture-record"
            }

            SectionHeader {
                text: qsTr("Output")
            }
            Card {
                width: parent.width

                Column {
                    width: parent.width
                    spacing: Tokens.padMedium

                    SettingRow {
                        icon: "folder"
                        title: qsTr("Save recordings to")
                        description: qsTr("Saved as MP4 (H.264).")
                    }
                    FolderRow {
                        key: "recordingFolder"
                        path: Preferences.recordingFolder
                        fallback: qsTr("Videos/Screencasts (default)")
                    }
                    Divider {}
                    SettingRow {
                        icon: "film"
                        title: qsTr("Encoder")
                        description: qsTr("Automatic uses the graphics card's encoder (NVIDIA NVENC) when there is one, and the processor otherwise. Processor only uses more CPU.")

                        Segmented {
                            options: [
                                {
                                    value: "auto",
                                    label: qsTr("Automatic")
                                },
                                {
                                    value: "software",
                                    label: qsTr("Processor only")
                                }
                            ]
                            current: Preferences.recordingEncoder
                            onChosen: value => Preferences.recordingEncoder = value
                        }
                    }
                    Divider {}
                    SettingRow {
                        icon: "quality"
                        title: qsTr("Quality")
                        description: qsTr("Lower numbers look better and make larger files. Default 23.")

                        Spin {
                            value: Preferences.recordingQuality
                            from: 10
                            to: 40
                            label: qsTr("Quality")
                            onMoved: value => Preferences.recordingQuality = value
                        }
                    }
                }
            }
        }
    }

    // Controls.

    component SectionHeader: Text {
        topPadding: Tokens.padSmall
        color: Tokens.text
        font.pointSize: Tokens.textBody
        font.bold: true
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }

    component Divider: Rectangle {
        width: parent ? parent.width : 0
        height: 1
        color: Tokens.border
    }

    component Card: Rectangle {
        id: card

        default property alias content: inner.data
        property bool clickable: false
        signal clicked

        height: inner.childrenRect.height + 2 * Tokens.padLarge
        radius: Tokens.radiusControl
        color: clickable && cardMouse.containsMouse ? Tokens.elevated : Tokens.surface
        border.color: Tokens.border
        Accessible.role: clickable ? Accessible.Button : Accessible.Grouping
        Accessible.onPressAction: if (clickable)
            clicked()

        MouseArea {
            id: cardMouse

            anchors.fill: parent
            enabled: card.clickable
            hoverEnabled: true
            cursorShape: card.clickable ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: card.clicked()
        }
        Item {
            id: inner

            x: Tokens.padLarge
            y: Tokens.padLarge
            width: card.width - 2 * Tokens.padLarge
            height: childrenRect.height
        }
    }

    // Icon, title and description on the left, the control on the right.
    component SettingRow: Item {
        id: row

        default property alias control: trailing.data
        property string icon
        property string title
        property string description

        width: parent ? parent.width : 0
        height: Math.max(texts.implicitHeight, trailing.childrenRect.height, 24)

        Icon {
            y: 2
            name: row.icon
            color: Tokens.text
        }
        Column {
            id: texts

            x: 34
            width: row.width - x - trailing.childrenRect.width - Tokens.padLarge
            spacing: 2

            Text {
                width: parent.width
                text: row.title
                color: Tokens.text
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textBody
            }
            Text {
                visible: row.description !== ""
                width: parent.width
                text: row.description
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
        }
        Item {
            id: trailing

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: childrenRect.width
            height: childrenRect.height
        }
    }

    component Toggle: Row {
        id: toggle

        property bool checked: false
        property string label
        signal toggled(bool value)

        function flip() {
            if (toggle.enabled)
                toggle.toggled(!toggle.checked);
        }

        spacing: Tokens.padSmall
        opacity: enabled ? 1 : 0.45
        activeFocusOnTab: true
        Accessible.role: Accessible.CheckBox
        Accessible.name: label
        Accessible.checkable: true
        Accessible.checked: checked
        Accessible.onToggleAction: flip()
        Accessible.onPressAction: flip()
        Keys.onSpacePressed: flip()

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: toggle.checked ? qsTr("On") : qsTr("Off")
            color: Tokens.text
            font.pointSize: Tokens.textHint
        }
        Rectangle {
            width: 40
            height: 22
            radius: 11
            color: toggle.checked ? Tokens.focus : "transparent"
            border.color: toggle.activeFocus ? Tokens.focus : (toggle.checked ? Tokens.focus : Tokens.muted)
            border.width: toggle.activeFocus ? Tokens.focusWidth : 1

            Rectangle {
                x: toggle.checked ? parent.width - width - 4 : 4
                anchors.verticalCenter: parent.verticalCenter
                width: 14
                height: 14
                radius: 7
                color: toggle.checked ? Tokens.surface : Tokens.muted

                Behavior on x {
                    NumberAnimation {
                        duration: 120
                    }
                }
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: toggle.flip()
            }
        }
    }

    // One choice out of a few, as joined buttons.
    component Segmented: Row {
        id: segmented

        property var options: []
        property string current
        signal chosen(string value)

        spacing: 0

        Repeater {
            model: segmented.options

            Rectangle {
                id: segment

                required property var modelData
                required property int index
                readonly property bool checked: segmented.current === modelData.value

                width: segmentText.implicitWidth + 2 * Tokens.padMedium
                height: 30
                radius: Tokens.radiusControl
                color: checked ? Tokens.focus : (segmentMouse.containsMouse ? Tokens.elevated : Tokens.canvas)
                border.color: activeFocus ? Tokens.focus : Tokens.border
                border.width: activeFocus ? Tokens.focusWidth : 1
                activeFocusOnTab: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.label
                Accessible.checked: checked
                Accessible.onPressAction: segmented.chosen(modelData.value)
                Keys.onSpacePressed: segmented.chosen(modelData.value)

                Text {
                    id: segmentText

                    anchors.centerIn: parent
                    text: segment.modelData.label
                    color: segment.checked ? Tokens.surface : Tokens.text
                    font.pointSize: Tokens.textHint
                }
                MouseArea {
                    id: segmentMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: segmented.chosen(segment.modelData.value)
                }
            }
        }
    }

    component Button: Rectangle {
        id: button

        property string text
        property string icon
        property string label: text
        signal clicked

        width: buttonRow.implicitWidth + 2 * Tokens.padMedium
        height: 30
        radius: Tokens.radiusControl
        opacity: enabled ? 1 : 0.45
        color: buttonMouse.containsMouse ? Tokens.elevated : Tokens.canvas
        border.color: activeFocus ? Tokens.focus : Tokens.border
        border.width: activeFocus ? Tokens.focusWidth : 1
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: clicked()
        Keys.onSpacePressed: clicked()

        Row {
            id: buttonRow

            anchors.centerIn: parent
            spacing: 6

            Icon {
                visible: button.icon !== ""
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                name: button.icon
            }
            Text {
                visible: button.text !== ""
                anchors.verticalCenter: parent.verticalCenter
                text: button.text
                color: Tokens.text
                font.pointSize: Tokens.textHint
            }
        }
        MouseArea {
            id: buttonMouse

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: button.clicked()
        }
    }

    component Spin: Row {
        id: spin

        property int value
        property int from
        property int to
        property string label
        signal moved(int value)

        spacing: 4

        Button {
            icon: "minus"
            label: qsTr("Less")
            enabled: spin.value > spin.from
            onClicked: spin.moved(Math.max(spin.from, spin.value - 1))
        }
        Rectangle {
            width: 44
            height: 30
            radius: Tokens.radiusControl
            color: Tokens.canvas
            border.color: Tokens.border
            Accessible.role: Accessible.SpinBox
            Accessible.name: spin.label
            Accessible.description: String(spin.value)

            Text {
                anchors.centerIn: parent
                text: spin.value
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
            MouseArea {
                anchors.fill: parent
                onWheel: wheel => spin.moved(Math.max(spin.from, Math.min(spin.to, spin.value + (wheel.angleDelta.y > 0 ? 1 : -1))))
            }
        }
        Button {
            icon: "plus"
            label: qsTr("More")
            enabled: spin.value < spin.to
            onClicked: spin.moved(Math.min(spin.to, spin.value + 1))
        }
    }

    component Keycap: Rectangle {
        id: keycap

        property string key

        width: Math.max(28, keyText.implicitWidth + 2 * Tokens.padSmall)
        height: 26
        radius: 6
        color: Tokens.elevated
        border.color: Tokens.border

        Text {
            id: keyText

            anchors.centerIn: parent
            text: keycap.key
            color: Tokens.text
            font.pointSize: Tokens.textHint
        }
    }

    component KeyCombo: Row {
        id: keyRow

        property var keys: []

        spacing: 4
        Accessible.role: Accessible.StaticText
        Accessible.name: keys.length > 0 ? keys.join(" + ") : qsTr("No shortcut")

        Repeater {
            model: keyRow.keys

            Keycap {
                required property string modelData

                key: modelData
            }
        }
        Text {
            visible: keyRow.keys.length === 0
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Not set")
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }

    // The "Enable <module>" card at the top of a module page.
    component EnableCard: Card {
        id: enableCard

        property var module: null

        width: parent ? parent.width : 0

        SettingRow {
            icon: enableCard.module ? enableCard.module.icon : ""
            title: enableCard.module ? qsTr("Enable %1").arg(enableCard.module.name) : ""
            description: enableCard.module ? enableCard.module.description : ""

            Toggle {
                checked: enableCard.module !== null && Preferences[enableCard.module.setting]
                label: enableCard.module ? qsTr("Enable %1").arg(enableCard.module.name) : ""
                onToggled: value => Preferences[enableCard.module.setting] = value
            }
        }
    }

    component ShortcutCard: Column {
        id: shortcutCard

        property string shortcut

        width: parent ? parent.width : 0
        spacing: Tokens.padMedium

        SectionHeader {
            text: qsTr("Shortcut")
        }
        Card {
            width: parent.width

            SettingRow {
                icon: "keyboard"
                title: qsTr("Activation shortcut")
                description: root.backend.canEditShortcuts ? qsTr("Shortcuts belong to the desktop. Change them in GNOME Settings, Apps, Daylayer.") : qsTr("Shortcuts belong to the desktop. Change them in its keyboard settings.")

                Row {
                    spacing: Tokens.padMedium

                    KeyCombo {
                        anchors.verticalCenter: parent.verticalCenter
                        keys: root.keysOf(root.backend.shortcuts[shortcutCard.shortcut])
                    }
                    Button {
                        visible: root.backend.canEditShortcuts
                        icon: "pen"
                        label: qsTr("Change in GNOME Settings")
                        onClicked: root.backend.openShortcutSettings()
                    }
                }
            }
        }
    }

    component FolderRow: Item {
        id: folderRow

        property string key
        property string path
        property string fallback

        width: parent ? parent.width : 0
        height: 30

        Rectangle {
            x: 34
            width: parent.width - x - folderButtons.width - Tokens.padSmall
            height: parent.height
            radius: Tokens.radiusControl
            color: Tokens.canvas
            border.color: Tokens.border

            Text {
                anchors.fill: parent
                anchors.leftMargin: Tokens.padSmall
                anchors.rightMargin: Tokens.padSmall
                verticalAlignment: Text.AlignVCenter
                text: root.folderLabel(folderRow.path, folderRow.fallback)
                color: folderRow.path.length > 0 ? Tokens.text : Tokens.muted
                elide: Text.ElideMiddle
                font.pointSize: Tokens.textHint
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Folder: %1").arg(text)
            }
        }
        Row {
            id: folderButtons

            anchors.right: parent.right
            spacing: Tokens.padSmall

            Button {
                visible: folderRow.path.length > 0
                text: qsTr("Use default")
                onClicked: Preferences[folderRow.key] = ""
            }
            Button {
                icon: "folder"
                text: qsTr("Choose…")
                onClicked: root.backend.chooseFolder(folderRow.key)
            }
        }
    }

    component NavItem: Rectangle {
        id: navItem

        property string page
        property string icon
        property string label
        property bool dimmed: false
        readonly property bool current: root.page === page

        width: parent ? parent.width : 0
        height: 36
        radius: Tokens.radiusControl
        color: current ? Tokens.elevated : (navMouse.containsMouse ? Tokens.canvas : "transparent")
        border.color: activeFocus ? Tokens.focus : "transparent"
        border.width: activeFocus ? Tokens.focusWidth : 0
        activeFocusOnTab: true
        Accessible.role: Accessible.PageTab
        Accessible.name: label
        Accessible.selected: current
        Accessible.onPressAction: root.page = page
        Keys.onSpacePressed: root.page = page
        Keys.onReturnPressed: root.page = page

        Rectangle {
            visible: navItem.current
            x: 0
            anchors.verticalCenter: parent.verticalCenter
            width: 3
            height: 16
            radius: 2
            color: Tokens.focus
        }
        Icon {
            x: Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            name: navItem.icon
            color: navItem.current ? Tokens.focus : Tokens.text
            opacity: navItem.dimmed ? 0.5 : 1
        }
        Text {
            x: Tokens.padMedium + 30
            anchors.verticalCenter: parent.verticalCenter
            text: navItem.label
            color: Tokens.text
            opacity: navItem.dimmed ? 0.5 : 1
            font.pointSize: Tokens.textBody
        }
        MouseArea {
            id: navMouse

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.page = navItem.page
        }
    }
}
