// SPDX-License-Identifier: GPL-3.0-or-later
// User preferences, saved by QSettings in ~/.config/daylayer/daylayer.conf under [preferences].
// C++ reads them through app/preferences.h, whose fallbacks must match the defaults here.
pragma Singleton

import QtCore
import Daylayer

Settings {
    category: "preferences"

    // Appearance.
    property string theme: "system" // system, light or dark
    property string accentColor: "orange" // A name in Tokens.accents.
    // Themes (ThemeCatalog) by name for the light and the dark look; empty for Daylayer's own.
    property string themeLight: ""
    property string themeDark: ""
    property string themes: "[]" // The user's own, as JSON: [{name, dark, colors}].
    property real interfaceSize: 1 // 1, 1.15 or 1.3.

    // Behaviour of the windows.
    property bool settingsEscapeCloses: true // The notes and the AI chat too.
    property bool confirmDeleting: true
    property string suggestionsDismissed: "" // Suggested keys not wanted, command ids, one per line.

    // The resource monitor: its numbers in GNOME's top bar, and the limits it warns about, in
    // percent and degrees; 0 for none.
    property bool monitorBarProcessor: false
    property bool monitorBarMemory: false
    property bool monitorBarTemperature: false
    property bool monitorBarNetwork: false
    property int monitorLimitProcessor: 0
    property int monitorLimitMemory: 0
    property int monitorLimitTemperature: 0

    // The widgets on the desktop.
    property bool desktopWidgetsHidden: false
    property bool desktopWidgetsLocked: false

    // Backups on a schedule (settings/BackupPage.qml).
    property string backupEvery: "off" // off, daily, weekly or monthly
    property string backupFolder: ""
    property int backupKeep: 5

    // Palette extensions (ADR 0012, settings/HomePage.qml): only the system ones start on.
    // preferences::extensionOn() in C++ has the same defaults.
    property bool appsEnabled: true
    property bool filesEnabled: true
    property bool systemSettingsEnabled: true
    property bool systemCommandsEnabled: true
    property bool calculatorEnabled: true
    property bool dockerEnabled: false
    property bool terminalEnabled: false
    property bool developerEnabled: false
    property bool clipboardEnabled: false
    property bool windowsEnabled: false
    property bool lookEnabled: false
    property bool webEnabled: false
    property bool translateEnabled: false
    property bool aiEnabled: false
    property bool everydayEnabled: false
    property bool emojiEnabled: false
    property bool snippetsEnabled: false
    property bool linksEnabled: false
    property bool focusEnabled: false
    property bool browserEnabled: false
    property bool calendarEnabled: false
    property bool widgetsEnabled: false
    property bool notesEnabled: false
    property bool monitorEnabled: false
    property bool desktopWidgetsEnabled: false
    property bool readerEnabled: false
    property bool dictationEnabled: false
    property bool desktopsEnabled: false
    property bool gesturesEnabled: false
    property bool rulerEnabled: false
    property bool mouseEnabled: false
    property bool awakeEnabled: false
    property bool colorPickerEnabled: false
    property bool mediaEnabled: false
    property bool extensionsEnabled: false // Those of others: the store and own folders.

    // Mouse tools.
    property bool mouseShake: true
    property bool mouseRing: false
    property bool mouseLines: false
    property int mouseSize: 100 // Percent, of the light, the ring and the lines.
    property string mouseColor: "" // "#rrggbb", or empty for the accent colour.
    property string mouseShakeEase: "normal" // "easy", "normal" or "hard".

    // Onboarding.
    property bool tourSeen: false // The welcome tour was finished or skipped.
    property bool paletteTips: true // A tip at the foot of the empty palette.
    property int paletteTip: 0 // How many tips were shown; each shows once.

    // Command palette.
    property int paletteRows: 9
    property int paletteGridColumns: 4 // 3 to 6, of pages with pictures; fewer are larger.
    property bool paletteClearQuery: true
    property bool paletteCompact: false // Only the search bar until something is typed.
    property bool paletteCompactFavorites: true // Favourites as icons in the compact bar.
    property string paletteMatching: "normal" // exact, normal or loose
    property string paletteListKeys: "emacs" // Ctrl+N and Ctrl+P; vim: Ctrl+J and Ctrl+K; or none
    property string palettePageKeys: "arrows" // Alt+Up and Alt+Down; or brackets: Ctrl+[ and Ctrl+]
    property string paletteEscape: "steps" // Clears, goes back, then closes; or close: at once
    property string appsAlsoIn: "" // More folders with .desktop files and AppImages, one per line.
    property string scriptsAlsoIn: "" // More folders with scripts, one per line.
    property bool paletteFiles: true // File names in the results.
    property bool paletteRecentFiles: false // The files opened last, while nothing is typed. Others may see them.
    property bool appKeysHide: true // A key given to an app hides it when it is in front.
    // Seconds that the palette stays where it was after it closes; 0 starts anew each time.
    property int paletteKeepSeconds: 0
    // Folders the file search leaves out, one per line: a name, or a path that may start with ~/.
    // Leave out build output, caches, program data and system folders (see file_index.cpp).
    property bool filesLeaveOutUsual: true
    // More files and folders left out, one per line: a name, a path that may start with ~/, or
    // a name ending after "*".
    property string filesAlsoLeftOut: ""
    property bool filesWholeComputer: false // Not only the home folder and mounted drives.
    property string filesAlsoSearch: "" // More folders to search, one per line.
    property bool filesDrives: true // Mounted drives too.
    property bool filesHidden: false // Hidden files and folders are found too.
    property bool filesInside: false // Search files looks into documents too, in GNOME's index.
    property string filesSort: "name" // A folder being browsed: name, modified or created.
    property bool paletteBookmarks: false // So are the bookmarks of Chromium-based browsers.
    property bool clipboardKeep: false // Save the history, to be there after a restart.
    property int clipboardMost: 100 // Clips kept, pinned ones aside.
    property int clipboardDays: 30 // Days a clip is kept, or 0 for as long as there is room.
    // Apps whose copies the history leaves out, one per line, by name or desktop id.
    property string clipboardIgnoredApps: ""
    property string clipboardPrimary: "paste" // What Enter does with a clip: paste or copy.
    property bool clipboardToTop: true // A clip that is used goes to the top.
    property bool clipboardPlain: false // Clips are pasted without their formatting.
    // Pasting clips one after another (ADR 0046): it starts anew after so many seconds, and each
    // text brings a new line.
    property int sequenceSeconds: 60
    property bool sequenceNewLine: true
    // Snippets: expand them as their keyword is typed in any app (ADR 0023): off, now, space
    // (once a space or punctuation follows) or discard (which is then left out); also inside
    // words; and the apps left alone, one per line, by name or desktop id.
    property string snippetExpand: "off"
    property bool snippetInWords: false
    property string snippetIgnoredApps: ""
    property string snippetPrimary: "paste" // What Enter does with a snippet: paste or copy.
    property int emojiColumns: 8 // 6 to 10; fewer are larger.
    property string emojiPrimary: "paste" // What Enter does with an emoji: paste or copy.
    property bool linkSelection: true // A quick link takes the selected or copied text.
    property int emojiTone: 0 // The skin tone put on emoji, 1 to 5; 0 for none (yellow).
    property bool paletteHistory: false // The browsers' history can be searched.
    property string paletteSearchWith: "browser" // browser, duckduckgo, google, bing or brave
    property string paletteAssistant: "auto" // auto, off, or a model such as claude or ollama/llama3.2
    property string aiQuickModel: "" // For questions in the palette; empty for paletteAssistant.
    property string aiChatModel: "" // For new chats in the window.
    property string aiCommandModel: "" // For AI commands without a model of their own.
    property string aiSendKey: "enter" // enter, or control for Ctrl+Enter.
    property real aiZoom: 1 // The size of the text in chats.
    // What Enter does with a message while an answer is coming: queue, or steer to stop that one.
    // Ctrl+Enter does the other.
    property string aiFollowUp: "queue"
    property bool aiNotify: true // Says when a chat has its answer and nobody looks at it.
    property bool aiStayAwake: true // The screen stays on while a chat waits for its answer.
    property bool aiOnTop: false // The chat window stays over the others.
    property bool aiHistory: true // AI chats are saved on this computer.
    property int aiNewChatAfter: 5 // Minutes; 0 always starts a new chat, -1 never does.
    property int aiArchiveAfter: 0 // Days until an unused chat goes to the archive; 0 for never.
    property bool aiWrapCode: true // Long lines of code in answers wrap.
    property string aiEnter: "type" // What Enter does with an answer in the palette: type (copy where Daylayer cannot type), copy or chat.
    property string aiTab: "quick" // Where Tab in the palette asks: quick, or chat for the window.
    property bool aiTabHint: true // "Ask AI" with its key beside the search.
    property string paletteBrowser: "" // A .desktop file; empty for the desktop's default.
    property int calculatorRemPixels: 16 // CSS pixels to the rem, for "2 rem in px".
    property string calculatorDecimal: "auto" // auto (the computer's language), point or comma
    property string temperatureUnit: "auto" // auto (the computer's language), c or f
    property string ownCurrency: "" // A code such as EUR, for "20 usd"; empty for the computer's.
    property string networkProxy: "system" // system, none, or http://host:port or socks5://host:port
    property bool trayIcon: false // Where the desktop shows such icons.
    // The features with an icon of their own there, where they are on.
    property string barIcons: "clipboard notes monitor calendar"
    property string translateWith: "mymemory" // Or "offline".
    property bool translateLive: false // Sends the text while it is typed.
    property bool webIcons: false // Fetches the icons of websites.
    property bool webPreviews: false // And the title and picture of links.
    property string translateFrom: "auto" // ISO 639-1 codes, or "auto" to guess.
    property string translateTo: "de"
    property string translatePrimary: "paste" // Or "copy".
    property bool translateSelection: true // The window opens with the selected text.

    // Calendar (settings/CalendarSettings.qml).
    property string calendarsOff: "" // GNOME calendars left out, one id per line.
    property string calendarFiles: "" // .ics files read as well, one per line.
    property int calendarBefore: 10 // Minutes before a meeting is on top; 0 for never.
    property int calendarAfter: 10 // How long it stays there once it has started.
    property int calendarRemind: 0 // Minutes before it a notification comes; 0 for none.
    property bool calendarInBar: false // The next meeting in GNOME's top bar.
    property int calendarBarBefore: 480 // Minutes before its start; 0 for when it starts.
    property bool calendarInBarTitle: true
    property bool calendarWholeDays: true
    property bool calendarOnlyCalls: false // On top, on the card and in notifications.

    // The palette's cards (settings/WidgetsSettings.qml): next, media, focus, reminders, weather
    // and clock, in their order.
    property string widgets: "next media focus"
    property bool widgetsShown: true // Off hides the row for a while, and keeps its cards.
    property string widgetSizes: "" // "media:2 next:1", how wide a card is beside the others.
    property string widgetWeatherPlace: ""
    property string widgetClockPlace: ""

    // Text from pictures (settings/ReaderSettings.qml).
    property string readerLanguages: "" // Tesseract's codes, "eng+deu"; empty for the system's.
    property bool readerIndex: false // Find screenshots and copied pictures by their text.

    // Dictation (settings/DictationSettings.qml).
    property string dictationModel: "base" // An id of SpeechModels, or the path of a file for whisper-cli.
    property string dictationLanguage: "auto" // A code of LocalTools.speechLanguages.
    property string dictationMicrophone: "" // The only one, from before there was a list.
    property string dictationMicrophones: "" // Device names in order, one per line.
    property string dictationVocabulary: "" // Names and words, one per line.
    property bool dictationTidy: true // Leave out "um", put spaces and capitals right.
    property string dictationOutput: "type" // type or copy
    property bool dictationHistory: false
    property string dictationRewrite: "none" // none, light or strong, by an AI model.
    property string dictationRewriteModel: "" // Empty for the default of AI answers.
    property string dictationInstructions: ""
    property string dictationStyles: "" // "Slack: short and friendly", one app a line.
    property bool dictationPauseMedia: true
    property bool dictationLowerMedia: false // Goes before pausing.
    property string dictationKeys: "enter" // What finishes and cancels while it listens: enter (and Esc), control (Ctrl with them) or none.
    property bool dictationSounds: false
    property bool dictationLive: true // The words in the text box or the pill while the user still speaks.

    // Windows (settings/WindowsSettings.qml).
    property int windowsGap: 0 // Pixels around and between tiled windows.
    property bool windowsCycleHalves: true // A half run again becomes 2/3, then 1/3.
    property bool windowsGapEdges: true // Before windowsScreenGap: the gap is at the edges too.
    // The gap at the screen's edges; -1 as windowsGapEdges says.
    property int windowsScreenGap: -1
    // What a half does when it is run again: "none", "sizes" or "screens"; empty as
    // windowsCycleHalves says.
    property string windowsCycling: ""
    property bool quitAsks: true // "Quit all apps" and "Quit all other apps" ask first.
    property string quitLeaves: "" // Apps that both leave open, one per line.
    property bool trashAsks: true
    // Dragging windows (launcher/tiling.h); off until the user turns it on.
    property bool windowsSnapEdges: false
    property bool windowsSnapCtrl: false // Ctrl shows the places of the screen's layout.
    property bool windowsSnapBar: true // Layouts at the top; only with one of the two above.
    property bool windowsSnapSides: true // Places at the other sides; likewise.
    property int windowsNear: 54 // Pixels from a side where they come.
    property string windowsHoldKey: "ctrl" // Or "alt" or "super".
    property bool windowsTitleMenu: false // Places in the menu of a title bar.
    property bool windowsTopBar: false // An icon in GNOME's top bar.
    property bool windowsArrows: false // Super+arrows go through the places.
    property bool windowsPerDesktop: false // A layout for each desktop.
    property bool windowsFill: true // "What goes here?"; only with one of the two above.
    property bool windowsNeighbours: false
    property bool windowsBorder: false
    property int windowsBorderWidth: 2
    property int windowsBorderRadius: -1 // As the window's own.
    property string windowsBorderColor: "" // The theme's accent.
    property bool windowsAutomatic: false
    property bool windowsReturn: false // Windows go back when their screen does.
    property bool windowsSession: false // Offers the last session after login.
    property bool windowsKeepBoth: false // Another tiling extension stays on; do not ask again.
    property string windowsLeftAlone: "" // Apps, one per line.
    property string windowsRules: "" // "Firefox: place 2, desktop 3", one per line.

    // Desktops (settings/DesktopsSettings.qml, launcher/desktop_parts.h).
    property bool desktopsVertical: false // One above the other.
    property bool desktopsScrollBar: true // Scrolling on GNOME's top bar goes to the next one.
    property string desktopsScrollEdge: "" // Or "left" or "right".
    property bool desktopsSign: true // The name, when it changes.
    property string desktopsStrip: "gnome" // "hidden", "left", "right", "top" or "bottom".
    property int desktopsStripSize: 12 // Percent of the screen.
    property bool desktopsStripNames: true
    property string desktopsDash: "gnome" // "top" or "hidden".
    property string desktopsCorners: "{}" // {"top-left": action, …, "bottom": action}.

    // Gestures (settings/GesturesSettings.qml).
    property string gestureActions: "{}" // {"3-left": action, …}; what is not there is GNOME's.
    property int gestureSpeed: 100 // Percent.

    // Notes (settings/NotesSettings.qml, notes/NotesWindow.qml).
    property string notesFolder: "" // Empty: Documents/Daylayer Notes.
    property bool notesOnTop: false // The window stays over the others.
    property int notesFullWidth: 1120 // The window's size, as it was last.
    property int notesFullHeight: 740
    property bool notesSidebar: true
    property int notesSidebarWidth: 240
    property bool notesSigns: false // Markdown's signs always show.
    property bool notesWrap: true // Long lines in text and code files.
    property int notesTabWidth: 4
    property bool notesSinkDone: false // Ticked tasks go below the open ones.
    property bool notesEscapeLeaves: false // Escape leaves the text, and only then closes.
    property int notesZoom: 100 // The text's size, in %.

    // Focus time (settings/FocusSettings.qml). Lists of apps have one per line: a name, a .desktop
    // file, or "@" and a category.
    property string focusMode: "block" // block (the first list) or allow (only the second).
    property string focusBlockedApps: ""
    property string focusAllowedApps: ""
    property string focusOwnCategories: "" // "Work: Firefox, Files" on each line.
    property int focusBreakMinutes: 5
    property int focusSnoozeMinutes: 3 // How long a blocked app may run when snoozed; 0 for never.
    property bool focusRestoreApps: false // Start the apps again that it quit.
    property bool focusBar: true

    // The browser extension (settings/BrowserSettings.qml).
    property bool browserTabs: true // Open tabs in the palette.
    property bool browserPages: true // Pages for the AI, when the user asks.
    property bool browserDictation: false // A dictation style by website.
    property string browserSiteMode: "off" // In focus time: off, block (the list) or allow (only it).
    property string browserSites: "" // One per line.
    property string browserPrivateSites: "" // Websites that no AI may read, one per line.

    // Apps asked to close when unused (settings/AppsSettings.qml): a name per line, and "= 10"
    // for minutes of its own.
    property string autoQuitApps: ""
    property int autoQuitMinutes: 3

    // System (settings/SystemSettings.qml).
    property bool darkSchedule: false
    property string darkFrom: "20:00"
    property string darkUntil: "07:00"
    property bool darkBySun: false // From sunset to sunrise, at darkPlace.
    property string darkPlace: ""
    property bool lookFollow: true // Daylayer's accent and mode follow the desktop's.
    property bool gameMode: false // Daylayer's keys rest while an app fills the screen.
    property bool yearCounts: false // Count uses for "My year", on this computer only.

    // Screenshot.
    property bool screenshotEnabled: false // An extension.
    property bool screenshotCopy: true
    property bool screenshotSave: true
    property bool screenshotCard: true // The picture in a corner afterwards.
    property string screenshotFolder: "" // Empty: Pictures/Screenshots.
    property string capturesAlsoIn: "" // More folders for the captures page, one per line.
    property string screenshotTool: "pen"
    property int screenshotTidyDays: 0 // Older ones go to the trash; 0 for never.
    property bool screenshotCursor: false // The mouse pointer is in screenshots.
    property bool screenshotToolbar: false // So are the overlay's toolbars, where they are over the area.
    // Drawing tool keys that differ from the ones in MarkupTools, as "tool=key" separated by
    // spaces; no key after the "=" means the tool has none.
    property string toolKeys: ""

    // Screen recording.
    property bool recordingEnabled: false // An extension.
    property string recordingFolder: "" // Empty: Videos/Screencasts.
    property string recordingEncoder: "auto" // auto or software
    property int recordingQuality: 23 // The H.264 quantizer; lower is better and larger.
    property int recordingFps: 60
    property int recordingMaxHeight: 0 // Larger videos are made smaller; 0 for no limit.
    property string recordingCodec: "h264" // h264, hevc or av1
    property int recordingCountdown: 0 // Seconds.
    property bool recordingGif: false // A GIF as well as the video.
    property bool recordingSeparateTracks: false // The microphone and the computer's sound also apart.
    property bool recordingWebcamView: true // The webcam shows on the screen while it is recorded.
    // What is recorded: area, screen, workspace, window, desktop (all screens) or none (no screen), and with
    // it the webcam, the microphone and the computer's sound.
    property string recordSource: "area"
    property bool recordWebcam: false
    property bool recordMicrophone: false
    property bool recordSystemAudio: false
    property string webcamDevice: "" // Device names; empty for automatic.
    property string microphoneDevice: ""
    property string webcamShape: "rounded" // rounded, circle or rectangle
    // The webcam's width and height, both as parts of the recording's width (core::WebcamPlace).
    property real webcamWidth: 0.25
    property real webcamHeight: 0.140625
    property bool webcamRatioLocked: true
    property string recordingSizeUnit: "px" // px or %, for sizes on the video.
    // Pictures on the video, from the bottom up, as JSON; see layers(). webcamLayer of them lie
    // under the webcam.
    property string recordingLayers: "[]"
    property int webcamLayer: 0
    property real webcamX: 1 // From 0 (left, top) to 1 (right, bottom).
    property real webcamY: 1
    property bool recordingCursor: true // The mouse pointer is in videos.
    // False: the toolbar hides while it would be in the video.
    property bool recordingToolbar: true
    // Where the recording toolbar starts: topLeft, top, topRight, left, right, bottomLeft, bottom
    // or bottomRight.
    property string recordingBarPosition: "top"
    property bool recordingBarVertical: false
    // Disappearing drawings: how long they stay, and the tools that make them besides the
    // disappearing pen (names from MarkupTools, separated by spaces).
    property int drawingFadeSeconds: 3
    property string drawingFadingTools: ""

    // Image editor frame (StudioWindow): background none, solid, gradient or image; the colour,
    // gradient preset and picture for each; padding in % of the picture's longer side; corner
    // radius in picture pixels; shadow 0 to 100; aspect ratio "auto" or "w:h"; export format.
    property string studioBackground: "gradient"
    property string studioColor: "#E9EDF5"
    property int studioGradient: 0
    property string studioImage: ""
    property int studioPadding: 8
    property int studioRadius: 12
    property int studioShadow: 40
    property string studioRatio: "auto"
    property string studioFormat: "png"
    property string downloadBrowser: "" // Whose sign-in the downloader uses; empty for none.
    property string videoQuality: "middle" // Of an export: small, middle or good.
    property string videoFormat: "mp4" // mp4, hevc, av1, webm, mov, gif or mp3.
    property int videoHeight: 0 // Of its shorter side; 0 for that of the project.
    // The screenshot overlay puts captures on the frame above (its Frame button).
    property bool screenshotFrame: false
    // Code screenshots: language and theme names as KSyntaxHighlighting knows them. The code
    // itself is not stored.
    property string codeLanguage: "Python"
    property string codeTheme: "GitHub Dark"

    // For CaptureController.startRecording(). Given to C++ as they are now, because Settings
    // writes its file a little later.
    function recordingOptions() {
        const webcams = RecordingDevices.webcams;
        return {
            source: recordSource,
            webcam: recordWebcam,
            // Not "default": PipeWire may then give a shared screen. "none" does not start.
            webcamDevice: webcamDevice || (webcams.length > 0 ? webcams[0].value : "none"),
            webcamShape: webcamShape,
            webcamWidth: webcamWidth,
            webcamHeight: webcamHeight,
            layers: layers(),
            webcamLayer: webcamLayer,
            webcamX: webcamX,
            webcamY: webcamY,
            microphone: recordMicrophone,
            microphoneDevice: microphoneDevice || "default",
            systemAudio: recordSystemAudio,
            fps: recordingFps,
            maxHeight: recordingMaxHeight,
            codec: recordingCodec,
            quality: recordingQuality,
            countdown: recordingCountdown,
            gif: recordingGif,
            separateTracks: recordingSeparateTracks
        };
    }

    // The pictures on the video: {file (a URL), x, y, width, height, free}. x and y are the top
    // left as parts of the recording's width and height; width and height are parts of its width
    // (core::LayerPlace). `free`: their proportion may change.
    function layers() {
        try {
            const list = JSON.parse(recordingLayers);
            return Array.isArray(list) ? list : [];
        } catch (error) {
            return [];
        }
    }
    function setLayers(list, under) {
        recordingLayers = JSON.stringify(list);
        webcamLayer = Math.max(0, Math.min(list.length, under));
    }
    // Changes some fields of one picture.
    function setLayer(index, changes) {
        const list = layers();
        if (index < 0 || index >= list.length)
            return;
        list[index] = Object.assign({}, list[index], changes);
        recordingLayers = JSON.stringify(list);
    }
    function removeLayer(index) {
        setLayers(layers().filter((_, i) => i !== index), webcamLayer - (index < webcamLayer ? 1 : 0));
    }

    // Reads what Daylayer's other process wrote: the recording toolbar and the settings window
    // are in different ones and both change these.
    function reload() {
        sync();
        recordingBarVertical = String(value("recordingBarVertical", false)) === "true";
        drawingFadeSeconds = Number(value("drawingFadeSeconds", 3));
        drawingFadingTools = String(value("drawingFadingTools", ""));
        toolKeys = String(value("toolKeys", ""));
        autoQuitApps = String(value("autoQuitApps", "")); // The palette changes it too.
        webcamX = Number(value("webcamX", 1));
        webcamY = Number(value("webcamY", 1));
        webcamWidth = Number(value("webcamWidth", 0.25));
        webcamHeight = Number(value("webcamHeight", 0.140625));
        webcamRatioLocked = String(value("webcamRatioLocked", true)) === "true";
    }
}
