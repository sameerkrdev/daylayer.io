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
    // The pages before this one, {page, y}, the last one last.
    property var visited: []
    property string shownPage: page // The page that `visited` gets next.
    property bool goingBack: false
    // Where to go once the page is there: {y}, or a setting {title, words}.
    property var goal: null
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
    onPageChanged: {
        if (!goingBack)
            visited = [...visited,
                {
                    page: shownPage,
                    y: flick.contentY
                }
            ].slice(-50);
        shownPage = page;
        clearMarks();
        glide.stop();
        flick.contentY = 0;
    }
    Component.onCompleted: {
        shownPage = page; // No longer a binding.
        visited = [];
        touring = !Preferences.tourSeen;
    }

    function back(): void {
        const last = visited[visited.length - 1];
        if (!last)
            return;
        visited = visited.slice(0, -1);
        goingBack = true;
        page = last.page;
        goingBack = false;
        goal = {
            y: last.y
        };
        arrived.restart();
    }

    // Where a page is, for the breadcrumb: {label, page}, itself last.
    function trailOf(id: string): var {
        const step = (label, page) => ({
                    label: label,
                    page: page
                });
        const home = step(qsTr("Home"), "home");
        if (id === "home")
            return [home];
        const feature = ExtensionCatalog.find(id);
        if (feature)
            return [home, step(ExtensionCatalog.groups.find(group => group.ids.includes(id))?.name ?? "", ""), step(feature.name, id)].filter(one => one.label !== "");
        const own = step(pages.find(one => one.page === id)?.label ?? "", id);
        return id === "gallery" ? [home, step(qsTr("Themes"), "themes"), own] : [home, own];
    }

    // Every page and every setting on them, for the search.
    function searchEntries(): var {
        const place = page => trailOf(page).slice(1).map(step => step.label).join(" › ");
        const all = pages.concat(ExtensionCatalog.all).map(entry => ({
                    page: entry.page ?? entry.id,
                    title: entry.label ?? entry.name,
                    description: entry.words ?? entry.description,
                    place: qsTr("Page")
                }));
        return all.concat(backend.settingsIndex().map(entry => Object.assign({
                place: place(entry.page)
            }, entry)));
    }

    function itemsIn(item: Item, wanted: var): var {
        if (wanted(item))
            return [item];
        let result = [];
        for (let i = 0; i < item.children.length; ++i)
            result = result.concat(itemsIn(item.children[i], wanted));
        return result;
    }
    function clearMarks(): void {
        for (const row of itemsIn(pageColumn, item => item instanceof SettingRow))
            row.marks = [];
        spot.parent = null;
    }
    // Marks what was searched for and brings the setting into view.
    function showGoal(): void {
        if (goal.y !== undefined) {
            flick.contentY = Math.max(0, Math.min(goal.y, flick.contentHeight - flick.height));
            return;
        }
        clearMarks();
        const has = text => goal.words.every(word => text.toLowerCase().includes(word));
        const rows = itemsIn(pageColumn, item => item instanceof SettingRow);
        const title = new RegExp("^" + goal.title.replace(/[.*+?^${}()|[\]\\]/g, "\\$&").replace(/%\d/g, ".*") + "$");
        for (const row of rows.filter(row => has(row.title + " " + row.description)))
            row.marks = goal.words;
        let target = rows.find(row => title.test(row.title));
        if (target) {
            target.marks = goal.words;
        } else {
            // Some pages draw their settings in a way of their own.
            target = itemsIn(pageColumn, item => item instanceof Text).find(text => title.test(text.text));
            spot.parent = target ?? null;
        }
        if (!target)
            return;
        // Some are under "More".
        for (let item = target; item; item = item.parent)
            if (item.more === false)
                item.more = true;
        glide.place = target;
        glideLater.restart();
    }

    // Whether a feature matches the sidebar's search: every word in its name, what it does or
    // its examples.
    function matches(entry, query) {
        const words = entry.page !== undefined ? [entry.label, entry.words] : [entry.name, entry.description].concat(entry.uses.map(u => u.slice(0, 2).join(" ")));
        const text = words.join(" ").toLowerCase();
        return query.toLowerCase().split(/\s+/).every(word => text.includes(word));
    }

    Shortcut {
        sequence: "Escape"
        enabled: Preferences.settingsEscapeCloses && !root.touring && !finder.visible
        onActivated: root.close()
    }
    Shortcut {
        sequence: "Ctrl+W"
        onActivated: root.close()
    }
    Shortcut {
        sequence: "Ctrl+F"
        enabled: !root.touring
        onActivated: finder.start()
    }
    Shortcut {
        sequences: [StandardKey.Back]
        enabled: !root.touring && !finder.visible
        onActivated: root.back()
    }
    TapHandler {
        acceptedButtons: Qt.BackButton
        onTapped: root.back()
    }

    // The new page needs a moment until its parts are in place.
    Timer {
        id: arrived

        interval: 60
        onTriggered: root.showGoal()
    }
    Timer {
        id: glideLater

        interval: 60
        onTriggered: glide.go()
    }
    NumberAnimation {
        id: glide

        property Item place

        function go(): void {
            const y = place.mapToItem(pageColumn, 0, 0).y + pageColumn.y - flick.height / 3;
            to = Math.max(0, Math.min(y, flick.contentHeight - flick.height));
            start();
        }

        target: flick
        property: "contentY"
        duration: 260
        easing.type: Easing.OutCubic
    }
    // Behind the text of a setting that is no SettingRow.
    Rectangle {
        id: spot

        // At first it belongs to the window, which it would fill.
        visible: parent !== null && parent !== root.contentItem
        anchors.fill: parent
        anchors.margins: -3
        z: -1
        radius: 4
        color: Tokens.selected
        border.color: Tokens.focus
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
            // Finds a page, as the search in PowerToys and Raycast settings does. Enter opens the
            // first match. SettingsSearch finds a setting.
            TextArea {
                id: navSearch

                width: parent.width
                singleLine: true
                label: qsTr("Find a page")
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

    SettingsHeader {
        id: header

        x: nav.x + nav.width
        width: parent.width - x
        canGoBack: root.visited.length > 0
        trail: root.trailOf(root.page)
        onBack: root.back()
        onOpened: page => root.page = page
        onSearchWanted: finder.start()
    }

    // Page content.
    Flickable {
        id: flick

        x: header.x
        y: header.height
        width: parent.width - x
        height: parent.height - y
        contentHeight: pageColumn.implicitHeight + 3 * Tokens.padLarge
        onMovementStarted: glide.stop()
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: pageColumn

            x: Math.max(Tokens.padLarge, (flick.width - width) / 2)
            y: Tokens.padLarge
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
        y: flick.y + flick.visibleArea.yPosition * flick.height
        width: 4
        height: flick.visibleArea.heightRatio * flick.height
        radius: 2
        color: Tokens.muted
        opacity: 0.6
    }

    SettingsSearch {
        id: finder

        anchors.fill: parent
        onVisibleChanged: if (visible && entries.length === 0)
            entries = root.searchEntries()
        onChosen: (entry, words) => {
            root.page = entry.page;
            root.goal = {
                title: entry.title,
                words: words
            };
            arrived.restart();
        }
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
                    mouse: mouseSettings,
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
            onShown: item => {
                glide.place = item;
                glideLater.restart();
            }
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
        id: mouseSettings

        MouseSettings {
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
