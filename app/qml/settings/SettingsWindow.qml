// SPDX-License-Identifier: GPL-3.0-or-later
// Settings window, laid out as Raycast's: the search and the pages at the left, Daylayer's own
// first and then one per feature (ExtensionCatalog) by name. The welcome tour covers it on the
// first start.
// Preferences are read and written through the Preferences singleton; `backend` does what QML
// cannot (desktop shortcuts, folder chooser, run at login, opening the palette).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property SettingsBackend backend
    property string page: "general" // One of `pages`, or a feature's id.
    property string message: ""
    property bool touring: false
    // The pages before this one, {page, y}, the last one last.
    property var visited: []
    property var ahead: [] // The same, of those gone back from.
    property string shownPage: page // The page that `visited` gets next.
    property bool goingBack: false
    // Where to go once the page is there: {y}, or a setting {title, words}.
    property var goal: null
    readonly property var feature: ExtensionCatalog.find(page)
    // The pages that are not features. `words` are for the search; those with an `inside` are opened
    // from that page and not listed.
    readonly property var pages: [
        {
            page: "general",
            icon: "sliders",
            label: qsTr("General"),
            words: qsTr("light dark accent size compact login startup theme temperature currency")
        },
        {
            page: "launcher",
            icon: "search",
            label: qsTr("Launcher"),
            words: qsTr("palette matching search results tips fallback")
        },
        {
            page: "shortcuts",
            icon: "keyboard",
            label: qsTr("Shortcuts"),
            words: qsTr("keys hotkeys short names alias suggested turn on off")
        },
        {
            page: "keyboard",
            icon: "text",
            label: qsTr("Keyboard"),
            words: qsTr("escape vim emacs caps lock hyper")
        },
        {
            page: "advanced",
            icon: "pen",
            label: qsTr("Advanced"),
            words: qsTr("proxy network backup export import restore passphrase schedule")
        },
        {
            page: "about",
            icon: "info",
            label: qsTr("About"),
            words: qsTr("version licence changelog new report a problem bug help tour")
        },
        {
            page: "themes",
            inside: "general",
            icon: "accent",
            label: qsTr("Theme studio"),
            words: qsTr("colours colors light dark contrast import export")
        },
        {
            page: "gallery",
            inside: "general",
            icon: "accent",
            label: qsTr("Theme gallery"),
            words: qsTr("colours colors light dark ready themes")
        },
        {
            page: "arrange",
            inside: "windows",
            icon: "grid",
            label: qsTr("Arrange windows"),
            words: qsTr("tiling snap edges layouts zones border rules session automatic")
        },
        {
            page: "backup",
            inside: "advanced",
            icon: "layers",
            label: qsTr("Backup"),
            words: qsTr("export import restore sync passphrase schedule")
        },
        {
            page: "guide",
            inside: "about",
            icon: "info",
            label: qsTr("Guide"),
            words: qsTr("help examples")
        },
        {
            page: "diagnostics",
            inside: "about",
            icon: "monitor",
            label: qsTr("Diagnostics"),
            words: qsTr("version portal session bug report programs installed")
        },
        {
            page: "aiModels",
            inside: "ai",
            icon: "monitor",
            label: qsTr("Models and providers"),
            words: qsTr("ai ollama claude openai key service server local test download")
        },
        {
            page: "aiPresets",
            inside: "ai",
            icon: "sliders",
            label: qsTr("AI presets"),
            words: qsTr("chat instructions ready-made import export")
        },
        {
            page: "aiCommands",
            inside: "ai",
            icon: "text",
            label: qsTr("Your AI commands"),
            words: qsTr("prompt selection placeholder import export")
        },
        {
            page: "aiTools",
            inside: "ai",
            icon: "sliders",
            label: qsTr("AI tools"),
            words: qsTr("folders web search log share claude code allow")
        },
        {
            page: "aiServers",
            inside: "ai",
            icon: "layers",
            label: qsTr("MCP servers"),
            words: qsTr("tools header token import program")
        },
        {
            page: "aiSkills",
            inside: "ai",
            icon: "note",
            label: qsTr("AI skills"),
            words: qsTr("folder instructions")
        },
        {
            page: "aiProjects",
            inside: "ai",
            icon: "folder",
            label: qsTr("AI projects"),
            words: qsTr("chats files instructions memory")
        },
        {
            page: "aiAutomations",
            inside: "ai",
            icon: "timer",
            label: qsTr("AI automations"),
            words: qsTr("schedule prompt cron daily")
        }
    ]
    readonly property var features: [...ExtensionCatalog.all].sort((a, b) => a.name.localeCompare(b.name))
    // Those from the store and the user's own folders; their pages are "extension:" and the id.
    readonly property var installed: Preferences.extensionsEnabled ? backend.extensions?.installed ?? [] : []
    readonly property var extension: installed.find(one => "extension:" + one.id === page) ?? null
    readonly property string label: feature?.name ?? extension?.name ?? pages.find(one => one.page === page)?.label ?? ""
    property bool managing: false // The dialog of the palette's cards, over their page.
    property bool about: false // What a feature does and needs, over its page.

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
        managing = page === "manage-cards" || (managing && page === "widgets");
        if (page === "manage-cards") { // From the palette's command.
            page = "widgets";
            return;
        }
        if (!goingBack) {
            visited = [...visited, here(shownPage)].slice(-50);
            ahead = [];
        }
        about = false;
        shownPage = page;
        message = "";
        clearMarks();
        glide.stop();
        flick.contentY = 0;
    }
    Component.onCompleted: {
        shownPage = page; // No longer a binding.
        visited = [];
        touring = !Preferences.tourSeen;
    }

    function here(page: string): var {
        return {
            page: page,
            y: flick.contentY
        };
    }
    function go(to: var): void {
        goingBack = true;
        page = to.page;
        goingBack = false;
        goal = {
            y: to.y
        };
        arrived.restart();
    }
    function back(): void {
        const last = visited[visited.length - 1];
        if (!last)
            return;
        ahead = [...ahead, here(page)];
        visited = visited.slice(0, -1);
        go(last);
    }
    function forward(): void {
        const next = ahead[ahead.length - 1];
        if (!next)
            return;
        visited = [...visited, here(page)];
        ahead = ahead.slice(0, -1);
        go(next);
    }

    // Every page and every setting on them, for the search.
    function searchEntries(): var {
        const own = pages.concat(features).map(entry => ({
                    own: true,
                    page: entry.page ?? entry.id,
                    title: entry.label ?? entry.name,
                    icon: entry.icon,
                    tint: entry.tint,
                    description: entry.words ?? [entry.description, ...entry.uses.map(use => use.slice(0, 2).join(" "))].join(" ")
                }));
        return own.concat(backend.settingsIndex());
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

    function enter(id: string): void {
        page = id;
        intoPage.restart();
    }

    Shortcut {
        sequence: "Escape"
        enabled: !root.touring && (finderField.text !== "" || Preferences.settingsEscapeCloses)
        onActivated: finderField.text !== "" ? finderField.clear() : root.close()
    }
    Shortcut {
        sequence: "Ctrl+W"
        onActivated: root.close()
    }
    Shortcut {
        sequence: "Ctrl+F"
        enabled: !root.touring
        onActivated: finderField.edit()
    }
    Shortcut {
        sequences: [StandardKey.Back]
        enabled: !root.touring
        onActivated: root.back()
    }
    Shortcut {
        sequences: [StandardKey.Forward]
        enabled: !root.touring
        onActivated: root.forward()
    }
    TapHandler {
        acceptedButtons: Qt.BackButton | Qt.ForwardButton
        onTapped: (point, button) => button === Qt.BackButton ? root.back() : root.forward()
    }

    // The new page needs a moment until its parts are in place.
    Timer {
        id: arrived

        interval: 60
        onTriggered: root.showGoal()
    }
    Timer {
        id: intoPage

        interval: 60
        onTriggered: pageColumn.nextItemInFocusChain(true)?.forceActiveFocus(Qt.TabFocusReason)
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
            flick.contentY = 0; // It is at the top.
        }

        target: root.backend
    }

    AiDefaults {
        backend: root.backend.ai
    }

    // Navigation.
    Rectangle {
        id: nav

        // A panel of its own, floating over the window as on macOS 26.
        x: Tokens.padSmall
        y: Tokens.padSmall
        // Grows with the window; at its smallest the longest name still fits.
        width: Math.max(256, Math.min(340, root.width / 6))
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

            // The search stays where it is; what it finds takes the place of the pages.
            TextArea {
                id: finderField

                function clear(): void {
                    text = "";
                    finder.typed = "";
                }

                width: parent.width
                singleLine: true
                label: qsTr("Search settings…")
                onEdited: text => {
                    if (finder.entries.length === 0)
                        finder.entries = root.searchEntries();
                    finder.typed = text;
                }
                onAccepted: finder.take()
                Keys.onUpPressed: finder.decrementCurrentIndex()
                Keys.onDownPressed: finder.incrementCurrentIndex()
            }
        }

        SettingsSearch {
            id: finder

            visible: typed.trim() !== ""
            x: Tokens.padSmall
            y: navTop.y + navTop.height + Tokens.padMedium
            width: parent.width - 2 * x
            height: parent.height - y - Tokens.space
            onChosen: (entry, words) => {
                root.page = entry.page;
                if (entry.own)
                    return;
                root.goal = {
                    title: entry.title,
                    words: words
                };
                arrived.restart();
            }
        }
        Flickable {
            visible: !finder.visible
            x: Tokens.padSmall
            y: navTop.y + navTop.height + Tokens.padMedium
            width: parent.width - 2 * Tokens.padSmall
            height: parent.height - y - Tokens.space
            contentHeight: navColumn.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: navColumn

                width: parent.width
                spacing: 2

                Repeater {
                    model: root.pages.filter(entry => !entry.inside)

                    PageItem {}
                }
                Item {
                    width: 1
                    height: Tokens.padMedium
                }
                Repeater {
                    model: root.features

                    NavItem {
                        required property var modelData

                        icon: modelData.icon
                        tint: modelData.tint
                        label: modelData.name
                        pill: modelData.beta === true ? qsTr("New") : ""
                        dimmed: !Preferences[modelData.setting]
                        current: root.page === modelData.id || root.pages.find(one => one.page === root.page)?.inside === modelData.id
                        onSelected: root.page = modelData.id
                        onEntered: root.enter(modelData.id)
                    }
                }
                Item {
                    visible: root.installed.length > 0
                    width: 1
                    height: Tokens.padMedium
                }
                Repeater {
                    model: root.installed

                    NavItem {
                        id: ownItem

                        required property var modelData

                        icon: "layers"
                        label: modelData.name
                        dimmed: !modelData.on
                        current: root.extension?.id === modelData.id
                        onSelected: root.page = "extension:" + modelData.id
                        onEntered: root.enter("extension:" + modelData.id)
                        onMenuWanted: at => extensionMenu.start(modelData, ownItem.mapToItem(extensionMenu.parent, at.x, at.y))
                    }
                }
            }
        }
    }

    component PageItem: NavItem {
        required property var modelData

        icon: modelData.icon
        label: modelData.label
        current: root.page === modelData.page || root.pages.find(one => one.page === root.page)?.inside === modelData.page
        onSelected: root.page = modelData.page
        onEntered: root.enter(modelData.page)
    }

    SettingsHeader {
        id: header

        x: nav.x + nav.width
        width: parent.width - x
        canGoBack: root.visited.length > 0
        canGoForward: root.ahead.length > 0
        title: root.label
        // A feature's page has its name in the page; a page that another one opened has none.
        titled: root.feature ? flick.contentY > 96 : flick.contentY > 8 || root.pages.find(one => one.page === root.page)?.inside !== undefined
        onBack: root.back()
        onForward: root.forward()

        ShortcutsFilter {
            id: shortcutsFilter

            visible: root.page === "shortcuts"
            anchors.verticalCenter: parent.verticalCenter
        }
        IconButton {
            visible: root.feature !== null
            anchors.verticalCenter: parent.verticalCenter
            icon: "info"
            label: qsTr("How to use it and what to know")
            onActivated: root.about = true
        }
        Toggle {
            visible: root.feature !== null
            anchors.verticalCenter: parent.verticalCenter
            checked: root.feature ? Preferences[root.feature.setting] : false
            label: qsTr("Turn on %1").arg(root.feature?.name ?? "")
            onToggled: value => {
                Preferences[root.feature.setting] = value;
                DesktopExtras.changed(); // Its icon in the top bar.
            }
        }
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
            y: Tokens.padSmall
            // The theme studio has three panes.
            width: Math.min(flick.width - 2 * Tokens.padLarge, ["themes", "gallery"].includes(root.page) ? 1500 : 820)
            spacing: Tokens.padMedium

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
                sourceComponent: root.feature ? featurePage : root.extension ? extensionPage : (({
                            launcher: launcherPage,
                            keyboard: keyboardPage,
                            advanced: advancedPage,
                            themes: themesPage,
                            arrange: arrangeSettings,
                            shortcuts: shortcutsPage,
                            backup: backupPage,
                            about: aboutPage,
                            gallery: themesPage,
                            diagnostics: diagnosticsPage,
                            guide: guidePage,
                            aiModels: aiModelsPage,
                            aiPresets: aiPresetsPage,
                            aiCommands: aiCommandsPage,
                            aiTools: aiToolsPage,
                            aiServers: aiServersPage,
                            aiSkills: aiSkillsPage,
                            aiProjects: aiProjectsPage,
                            aiAutomations: aiAutomationsPage
                        })[root.page] ?? generalPage)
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

    Loader {
        active: root.about && root.feature !== null
        sourceComponent: FeatureInfo {
            entry: root.feature
            backend: root.backend
            onClosed: root.about = false
        }
    }

    // A right click on an extension in the sidebar.
    PaletteActions {
        id: extensionMenu

        property var entry: null

        function start(extension: var, at: point): void {
            entry = extension;
            open([
                {
                    title: extension.on ? qsTr("Disable") : qsTr("Enable"),
                    icon: extension.on ? "close" : "check"
                },
                {
                    title: extension.developing ? qsTr("Stop loading this folder") : qsTr("Uninstall…"),
                    icon: "trash",
                    confirm: true
                }
            ], extension.name);
            x = at.x;
            y = Math.max(0, Math.min(at.y, root.height - height));
            forceActiveFocus();
        }

        z: 5
        searchable: false
        ownKeys: true
        Keys.onShortcutOverride: event => event.accepted = true
        Keys.onPressed: event => event.accepted = handleKey(event, "")
        onActiveFocusChanged: if (!activeFocus)
            visible = false
        onChosen: index => {
            visible = false;
            if (index === 0)
                root.backend.extensions.setOn(entry.id, !entry.on);
            else
                root.page = "extension:" + entry.id; // Which asks before it deletes anything.
        }
    }

    WelcomeTour {
        anchors.fill: parent
        visible: root.touring
        backend: root.backend
        onDone: root.touring = false
    }

    Component {
        id: generalPage

        GeneralPage {
            backend: root.backend
            onOpened: page => root.page = page
        }
    }
    Component {
        id: launcherPage

        LauncherPage {
            backend: root.backend
        }
    }
    Component {
        id: keyboardPage

        KeyboardPage {
            backend: root.backend
        }
    }
    Component {
        id: advancedPage

        AdvancedPage {
            onOpened: page => root.page = page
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
        id: extensionPage

        InstalledExtension {
            entry: root.extension ?? {}
            extensions: root.backend.extensions
            open: true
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
                    translate: translateSettings,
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
                    emoji: emojiSettings,
                    snippets: snippetSettings,
                    links: linkSettings,
                    focus: focusSettings,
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
            query: shortcutsFilter.query
            show: shortcutsFilter.show
            feature: shortcutsFilter.feature
            onOpened: page => root.page = page
        }
    }
    Component {
        id: themesPage

        ThemesPage {
            backend: root.backend
            pageHeight: flick.height - 2 * Tokens.padLarge
        }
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
            onOpened: page => root.page = page
            onTourWanted: root.touring = true
        }
    }
    Component {
        id: appsSettings

        AppsSettings {
            backend: root.backend
        }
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

        FilesSettings {
            backend: root.backend
        }
    }
    Component {
        id: calculatorSettings

        CalculatorSettings {
            backend: root.backend
        }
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
            onOpened: page => root.page = page
        }
    }
    Component {
        id: arrangeSettings

        ArrangeSettings {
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
        id: emojiSettings

        EmojiSettings {}
    }
    Component {
        id: snippetSettings

        SnippetSettings {}
    }
    Component {
        id: linkSettings

        LinkSettings {
            backend: root.backend
        }
    }
    Component {
        id: focusSettings

        FocusSettings {}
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
            backend: root.backend
            managing: root.managing
            onManageWanted: on => root.managing = on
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
        id: translateSettings

        TranslateSettings {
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
            onOpened: page => root.page = page
        }
    }
    Component {
        id: aiModelsPage

        Column {
            spacing: Tokens.padMedium

            AiProviders {
                width: parent.width
                backend: root.backend.ai
            }
            AiModels {
                width: parent.width
                backend: root.backend.ai
                open: true
            }
        }
    }
    Component {
        id: aiPresetsPage

        AiEntries {
            backend: root.backend.ai
            settings: root.backend
            kind: "preset"
        }
    }
    Component {
        id: aiCommandsPage

        AiEntries {
            backend: root.backend.ai
            settings: root.backend
            kind: "command"
        }
    }
    Component {
        id: aiToolsPage

        AiToolSettings {
            tools: root.backend.ai.tools
        }
    }
    Component {
        id: aiServersPage

        Column {
            spacing: Tokens.padMedium

            AiToolsOff {
                tools: root.backend.ai.tools
            }
            AiServers {
                visible: root.backend.ai.tools.on
                width: parent.width
                tools: root.backend.ai.tools
            }
        }
    }
    Component {
        id: aiSkillsPage

        Column {
            spacing: Tokens.padMedium

            AiToolsOff {
                tools: root.backend.ai.tools
            }
            AiSkills {
                visible: root.backend.ai.tools.on
                width: parent.width
                tools: root.backend.ai.tools
            }
        }
    }
    Component {
        id: aiProjectsPage

        AiProjects {
            backend: root.backend.ai
        }
    }
    Component {
        id: aiAutomationsPage

        Column {
            spacing: Tokens.padMedium

            AiToolsOff {
                tools: root.backend.ai.tools
            }
            AiAutomations {
                visible: root.backend.ai.tools.on
                width: parent.width
                backend: root.backend.ai
            }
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
