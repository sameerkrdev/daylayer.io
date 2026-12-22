// SPDX-License-Identifier: GPL-3.0-or-later
// Settings window, laid out like macOS System Settings: Home, General, Shortcuts and the guide on
// the left, then one page per feature (ExtensionCatalog), each with everything about it. The
// welcome tour covers it on the first start.
// Preferences are read and written through the Preferences singleton; `backend` does what QML
// cannot (desktop shortcuts, folder chooser, run at login, opening the palette).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property SettingsBackend backend
    property string page: "home" // One of `pages`, or a feature's id.
    property string message: ""
    property bool touring: false
    property string navQuery: "" // The sidebar's search.
    readonly property var feature: ExtensionCatalog.find(page)
    // The pages that are not features. `words` are for the search.
    readonly property var pages: [
        {
            page: "home",
            icon: "grid",
            label: qsTr("Home"),
            words: ""
        },
        {
            page: "general",
            icon: "sliders",
            label: qsTr("General"),
            words: qsTr("light dark accent size escape compact login startup matching vim emacs")
        },
        {
            page: "themes",
            icon: "accent",
            label: qsTr("Themes"),
            words: qsTr("colours colors light dark contrast import export")
        },
        {
            page: "shortcuts",
            icon: "keyboard",
            label: qsTr("Shortcuts"),
            words: qsTr("keys hotkeys short names alias suggested")
        },
        {
            page: "backup",
            icon: "layers",
            label: qsTr("Backup"),
            words: qsTr("export import restore sync passphrase schedule")
        },
        {
            page: "guide",
            icon: "info",
            label: qsTr("Guide"),
            words: qsTr("help examples")
        },
        {
            page: "gallery",
            icon: "accent",
            label: qsTr("Theme gallery"),
            words: qsTr("colours colors light dark ready themes")
        },
        {
            page: "diagnostics",
            icon: "info",
            label: qsTr("Diagnostics"),
            words: qsTr("version portal session bug report programs installed")
        },
        {
            page: "about",
            icon: "star",
            label: qsTr("About"),
            words: qsTr("version licence changelog new report a problem bug")
        }
    ]

    title: qsTr("Daylayer Settings")
    width: 1040
    height: 700
    minimumWidth: 760
    minimumHeight: 480
    color: Tokens.canvas
    // The recording toolbar, in another process, changes some of them.
    onActiveChanged: if (active)
        Preferences.reload()
    onPageChanged: flick.contentY = 0
    Component.onCompleted: touring = !Preferences.tourSeen

    // Whether a feature matches the sidebar's search: every word in its name, what it does or
    // its examples.
    function matches(entry, query) {
        const words = entry.page !== undefined ? [entry.label, entry.words] : [entry.name, entry.description].concat(entry.uses.map(u => u.slice(0, 2).join(" ")));
        const text = words.join(" ").toLowerCase();
        return query.toLowerCase().split(/\s+/).every(word => text.includes(word));
    }

    Shortcut {
        sequence: "Escape"
        enabled: Preferences.settingsEscapeCloses && !root.touring
        onActivated: root.close()
    }
    Shortcut {
        sequence: "Ctrl+W"
        onActivated: root.close()
    }
    Shortcut {
        sequence: "Ctrl+F"
        onActivated: navSearch.edit()
    }

    Connections {
        function onFolderChosen(key: string, path: string) {
            if (key in Preferences) // A widget's folder is not one.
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

        // A panel of its own, floating over the window as on macOS 26.
        x: Tokens.padSmall
        y: Tokens.padSmall
        width: 228
        height: parent.height - 2 * Tokens.padSmall
        radius: Tokens.radiusTransient
        color: Tokens.side
        border.color: Tokens.border

        Column {
            id: navTop

            x: Tokens.padSmall
            y: Tokens.padSmall
            width: parent.width - 2 * Tokens.padSmall
            spacing: Tokens.padSmall

            Row {
                height: 48
                leftPadding: Tokens.padSmall
                spacing: Tokens.padMedium

                Logo {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 24
                    height: 24
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Daylayer")
                    color: Tokens.text
                    font.pointSize: Tokens.textBody * 1.15
                    font.weight: Font.Bold
                }
            }
            // Finds a feature, as the search in PowerToys and Raycast settings does. Enter
            // opens the first match.
            TextArea {
                id: navSearch

                width: parent.width
                singleLine: true
                label: qsTr("Search settings")
                onEdited: text => root.navQuery = text.trim()
                onAccepted: {
                    const first = root.pages.concat(ExtensionCatalog.all).find(e => root.matches(e, root.navQuery));
                    if (first)
                        root.page = first.page ?? first.id;
                }
            }
        }

        Flickable {
            x: Tokens.padSmall
            y: navTop.y + navTop.height + Tokens.padSmall
            width: parent.width - 2 * Tokens.padSmall
            height: tourItem.y - y - Tokens.space
            contentHeight: navColumn.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: navColumn

                width: parent.width
                spacing: 2

                Repeater {
                    model: root.pages.filter(e => root.navQuery === "" || root.matches(e, root.navQuery))

                    NavItem {
                        required property var modelData

                        icon: modelData.icon
                        label: modelData.label
                        current: root.page === modelData.page
                        onSelected: root.page = modelData.page
                    }
                }
                Repeater {
                    model: ExtensionCatalog.groups

                    Column {
                        id: group

                        required property var modelData
                        readonly property var entries: modelData.ids.map(id => ExtensionCatalog.find(id)).filter(e => root.navQuery === "" || root.matches(e, root.navQuery))

                        visible: entries.length > 0
                        width: parent.width
                        spacing: 2

                        Text {
                            leftPadding: Tokens.padSmall
                            topPadding: Tokens.padMedium
                            bottomPadding: Tokens.space
                            text: group.modelData.name
                            color: Tokens.muted
                            font.pointSize: Tokens.textHint
                            font.weight: Font.DemiBold
                        }
                        Repeater {
                            model: group.entries

                            NavItem {
                                required property var modelData

                                icon: modelData.icon
                                tint: modelData.tint
                                label: modelData.name
                                dimmed: !Preferences[modelData.setting]
                                current: root.page === modelData.id
                                onSelected: root.page = modelData.id
                            }
                        }
                    }
                }
                Text {
                    visible: root.navQuery !== "" && !root.pages.concat(ExtensionCatalog.all).some(e => root.matches(e, root.navQuery))
                    leftPadding: Tokens.padSmall
                    topPadding: Tokens.padMedium
                    text: qsTr("Nothing matches")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }
        }

        // Pinned at the foot, as "Welcome to PowerToys" is.
        NavItem {
            id: tourItem

            x: Tokens.padSmall
            y: parent.height - height - Tokens.padSmall
            width: parent.width - 2 * Tokens.padSmall
            icon: "star"
            tint: Tokens.accentFill
            label: qsTr("Welcome tour")
            onSelected: root.touring = true
        }
    }

    // Page content.
    Flickable {
        id: flick

        x: nav.x + nav.width
        width: parent.width - x
        height: parent.height
        contentHeight: pageColumn.implicitHeight + 2 * Tokens.padLarge * 2
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: pageColumn

            x: Math.max(Tokens.padLarge, (flick.width - width) / 2)
            y: Tokens.padLarge * 2
            width: Math.min(flick.width - 2 * Tokens.padLarge, 720)
            spacing: Tokens.padMedium

            Text {
                visible: text !== ""
                text: root.page === "home" ? "" : root.pages.find(e => e.page === root.page)?.label ?? ""
                color: Tokens.text
                font.pointSize: Tokens.textTitle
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
                sourceComponent: root.feature ? featurePage : (({
                            general: generalPage,
                            themes: themesPage,
                            shortcuts: shortcutsPage,
                            backup: backupPage,
                            about: aboutPage,
                            gallery: themeGallery,
                            diagnostics: diagnosticsPage,
                            guide: guidePage
                        })[root.page] ?? homePage)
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

    WelcomeTour {
        anchors.fill: parent
        visible: root.touring
        backend: root.backend
        onDone: root.touring = false
    }

    Component {
        id: homePage

        HomePage {
            backend: root.backend
            onOpened: id => root.page = id
            onTourWanted: root.touring = true
        }
    }
    Component {
        id: generalPage

        GeneralPage {
            backend: root.backend
        }
    }
    Component {
        id: guidePage

        GuidePage {
            backend: root.backend
            onOpened: id => root.page = id
        }
    }
    Component {
        id: featurePage

        FeaturePage {
            entry: root.feature
            backend: root.backend
            settingsPage: ({
                    apps: appsSettings,
                    terminal: terminalSettings,
                    files: filesSettings,
                    systemCommands: systemSettings,
                    clipboard: clipboardSettings,
                    web: webSettings,
                    browser: browserSettings,
                    ai: aiSettings,
                    calculator: calculatorSettings,
                    windows: windowsSettings,
                    look: lookSettings,
                    desktops: desktopsSettings,
                    gestures: gesturesSettings,
                    monitor: monitorSettings,
                    desktopWidgets: desktopWidgetsSettings,
                    everyday: everydaySettings,
                    calendar: calendarSettings,
                    widgets: widgetsSettings,
                    notes: notesSettings,
                    reader: readerSettings,
                    dictation: dictationSettings,
                    screenshot: screenshotPage,
                    recording: recordingPage,
                    extensions: storePage
                })[entry.id] ?? null
        }
    }
    Component {
        id: shortcutsPage

        ShortcutsPage {
            backend: root.backend
        }
    }
    Component {
        id: themesPage

        ThemesPage {
            backend: root.backend
            onGalleryWanted: root.page = "gallery"
        }
    }
    Component {
        id: themeGallery

        ThemeGallery {}
    }
    Component {
        id: diagnosticsPage

        DiagnosticsPage {
            backend: root.backend
        }
    }
    Component {
        id: backupPage

        BackupPage {
            backend: root.backend
        }
    }
    Component {
        id: aboutPage

        AboutPage {
            backend: root.backend
        }
    }
    Component {
        id: appsSettings

        AppsSettings {}
    }
    Component {
        id: systemSettings

        SystemSettings {}
    }
    Component {
        id: terminalSettings

        TerminalSettings {
            backend: root.backend
        }
    }
    Component {
        id: filesSettings

        FilesSettings {}
    }
    Component {
        id: calculatorSettings

        CalculatorSettings {}
    }
    Component {
        id: monitorSettings

        MonitorSettings {
            backend: root.backend
        }
    }
    Component {
        id: desktopWidgetsSettings

        DesktopWidgetsSettings {
            backend: root.backend
        }
    }
    Component {
        id: windowsSettings

        WindowsSettings {
            backend: root.backend
        }
    }
    Component {
        id: lookSettings

        LookSettings {
            backend: root.backend
        }
    }
    Component {
        id: desktopsSettings

        DesktopsSettings {
            backend: root.backend
        }
    }
    Component {
        id: gesturesSettings

        GesturesSettings {
            backend: root.backend
        }
    }
    Component {
        id: everydaySettings

        Column {
            spacing: Tokens.padMedium

            SnippetSettings {
                width: parent.width
            }
            FocusSettings {
                width: parent.width
            }
        }
    }
    Component {
        id: calendarSettings

        CalendarSettings {
            backend: root.backend
        }
    }
    Component {
        id: widgetsSettings

        WidgetsSettings {
            extensions: root.backend.extensions
        }
    }
    Component {
        id: readerSettings

        ReaderSettings {}
    }
    Component {
        id: dictationSettings

        DictationSettings {
            ai: root.backend.ai
        }
    }
    Component {
        id: storePage

        StorePage {
            store: root.backend.store
            extensions: root.backend.extensions
        }
    }
    Component {
        id: clipboardSettings

        ClipboardSettings {}
    }
    Component {
        id: notesSettings

        NotesSettings {
            backend: root.backend
        }
    }
    Component {
        id: webSettings

        WebSettings {
            backend: root.backend
        }
    }
    Component {
        id: browserSettings

        BrowserSettings {
            backend: root.backend.browser
        }
    }
    Component {
        id: aiSettings

        AiSettings {
            backend: root.backend.ai
        }
    }
    Component {
        id: screenshotPage

        ScreenshotPage {
            backend: root.backend
        }
    }
    Component {
        id: recordingPage

        RecordingPage {
            backend: root.backend
        }
    }
}
