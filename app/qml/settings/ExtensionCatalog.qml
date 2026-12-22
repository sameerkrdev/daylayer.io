// SPDX-License-Identifier: GPL-3.0-or-later
// The built-in extensions (ADR 0012), with what the store and its detail pages show about them.
// The texts follow the user guide in site/. Each entry:
//   id; tint: its tile colour; icon; name; description: one line; system: on at first; setting: its Preferences switch;
//   shortcut: its own keys, if any; needs: what else it needs, or "";
//   online: what goes online and when, or ""; pictures: qrc URLs (.gif and .webp move);
//   uses: [what to type or search, what you get, the text "Try it" types in the palette if any];
//   tips: sentences; limits: what is not tested.
pragma Singleton

import QtQuick

QtObject {
    readonly property string pictures: "qrc:/daylayer/extensions/"
    // The settings sidebar groups features under these, as PowerToys does. Every id is in one.
    readonly property var groups: [
        {
            name: qsTr("Palette"),
            ids: ["apps", "files", "systemSettings", "systemCommands", "calculator", "web", "browser", "ai", "widgets"]
        },
        {
            name: qsTr("Capture"),
            ids: ["screenshot", "recording", "reader"]
        },
        {
            name: qsTr("Everyday"),
            ids: ["clipboard", "calendar", "everyday", "notes", "dictation", "windows", "desktops", "gestures", "look", "monitor", "desktopWidgets"]
        },
        {
            name: qsTr("Developer"),
            ids: ["docker", "terminal", "developer"]
        },
        {
            name: qsTr("From others"),
            ids: ["extensions"]
        }
    ]

    readonly property var all: [
        {
            id: "apps",
            tint: "#5E5CE6",
            icon: "grid",
            name: qsTr("Apps"),
            description: qsTr("Start, uninstall and open files with installed apps."),
            system: true,
            setting: "appsEnabled",
            needs: "",
            online: "",
            pictures: [],
            uses: [["vsc", qsTr("Visual Studio Code: names do not have to be exact"), "vsc"], [qsTr("An app, then Ctrl+K"), qsTr("Open with arguments, quit, force quit, restart, hide, copy its name or path, add to favourites, set an alias or keys, add to a group, uninstall")], [qsTr("An app, then Find leftover files"), qsTr("Its settings and cache folders, to move to the trash")], [qsTr("An app, then Quit by itself when unused"), qsTr("Asks it to close after some minutes without use")]],
            tips: [qsTr("What you use most comes first."), qsTr("AppImages and other apps outside the usual folders: add their folder below."), qsTr("A group starts several apps, files or links at once. Press Ctrl+K on the first one and choose Add to a group.")],
            limits: []
        },
        {
            id: "files",
            tint: "#0A84FF",
            icon: "folder",
            name: qsTr("Files"),
            description: qsTr("Find files and folders, recent files and paths such as ~/."),
            system: true,
            setting: "filesEnabled",
            needs: "",
            online: "",
            pictures: [],
            uses: [[qsTr("Part of a name"), qsTr("Files and folders anywhere in your home folder and on drives; Ctrl+Space shows a preview with size and dates")], [qsTr("Search files"), qsTr("Only names; Ctrl+P picks a type such as Documents or Images, .pdf or ext:pdf one ending"), "Search files"], ["~/  /", qsTr("Browse folders; Tab goes into the chosen folder, Shift+Tab up"), "~/"], [qsTr("Search inside files"), qsTr("Words in documents, from GNOME's own index"), "Search inside files"], [qsTr("Recent files"), qsTr("What you opened lately"), "Recent files"], [qsTr("A file, then Ctrl+K"), qsTr("Open with, rename, move, compress, convert pictures and videos, save as a quick link, leave out of the search, move to trash")], [qsTr("Read the file names again"), qsTr("After you add a folder or an ignore file"), "Read the file names again"]],
            tips: [qsTr("Converting makes a new file beside the old one. Nothing is overwritten.")],
            limits: [qsTr("Video needs ffmpeg, and joining PDFs needs pdfunite. Those two are not tested yet.")]
        },
        {
            id: "systemSettings",
            tint: "#8E8E93",
            icon: "sliders",
            name: qsTr("System settings"),
            description: qsTr("Open a page of the system settings."),
            system: true,
            setting: "systemSettingsEnabled",
            needs: "",
            online: "",
            pictures: [],
            uses: [[qsTr("privacy, wi-fi, display…"), qsTr("That page of the system settings"), "display"]],
            tips: [],
            limits: []
        },
        {
            id: "systemCommands",
            tint: "#FF453A",
            icon: "power",
            name: qsTr("System commands"),
            description: qsTr("Lock, sleep, sound, dark mode, media, Wi-Fi, Bluetooth and this computer's facts."),
            system: true,
            setting: "systemCommandsEnabled",
            needs: "",
            online: "",
            pictures: [],
            uses: [[qsTr("lock, sleep, restart, dark mode, mute…"), qsTr("Does it; the ones you cannot take back ask first"), "dark mode"], [qsTr("volume 50, camera, airplane, hidden files"), qsTr("Set the volume, turn off the camera or the radios, show hidden files"), "volume"], [qsTr("Eject drives"), qsTr("Eject one removable drive or all"), "Eject drives"], [qsTr("Wi-Fi networks"), qsTr("Join or leave a network"), "Wi-Fi networks"], [qsTr("Bluetooth devices"), qsTr("Connect or disconnect"), "Bluetooth devices"], [qsTr("Sound devices"), qsTr("Choose the speaker and microphone"), "Sound devices"], [qsTr("Volume of apps"), qsTr("Louder, quieter or mute for one app"), "Volume of apps"], [qsTr("Games"), qsTr("Steam and other installed games"), "Games"], [qsTr("My year with Daylayer"), qsTr("What you used most, if you turn counting on below"), "My year"], [qsTr("Now playing"), qsTr("Play, pause and skip"), "Now playing"], [qsTr("About this computer"), qsTr("Memory, disk, battery and address"), "About this computer"]],
            tips: [],
            limits: [qsTr("Listing is tested. Connecting, switching and stopping are not tested yet. Nor are resting keys in a real game and starting Steam games.")]
        },
        {
            id: "calculator",
            tint: "#FF9F0A",
            icon: "calculator",
            name: qsTr("Calculator and clock"),
            description: qsTr("Sums, units, money, colours, number bases, dates and time zones."),
            system: true,
            setting: "calculatorEnabled",
            needs: "",
            online: "",
            pictures: ["palette-answer.png"],
            uses: [["12% of 80 + 10", "19.6", "12% of 80 + 10"], ["10 km in miles", qsTr("Another unit. Ctrl+K swaps the units"), "10 km in miles"], ["255 to base 7", qsTr("Another number base"), "255 to base 7"], ["1.75 as fraction", qsTr("A fraction"), "1.75 as fraction"], ["15% tip on 80 split 2", qsTr("Tip, discount, VAT, interest"), "15% tip on 80 split 2"], ["oklch(0.6 0.15 250)", qsTr("A colour in nine formats"), "oklch(0.6 0.15 250)"], ["contrast #777 on #fff", qsTr("WCAG contrast"), "contrast #777 on #fff"], ["time in tokyo", qsTr("The time elsewhere"), "time in tokyo"], ["diff paris", qsTr("How far ahead or behind"), "diff paris"], ["what week is it", qsTr("The week number"), "what week is it"], ["9:00 to 17:30", qsTr("Hours between two times"), "9:00 to 17:30"], ["days until 25 dec", qsTr("A number of days"), "days until 25 dec"], ["unix 1700000000", qsTr("A date"), "unix 1700000000"]],
            tips: [qsTr("Enter copies the answer; Ctrl+Enter types it into the app you came from, with the GNOME extension. Ctrl+K has more."), qsTr("Calculator history lists your past answers. Pin the ones to keep.")],
            limits: []
        },
        {
            id: "screenshot",
            tint: "#FF375F",
            icon: "camera",
            name: qsTr("Screenshot"),
            description: qsTr("Select an area, mark it up, then copy or save it. Also tall pages, by scrolling."),
            system: false,
            setting: "screenshotEnabled",
            shortcut: "capture-screenshot",
            needs: "",
            online: "",
            pictures: [],
            uses: [[qsTr("The screenshot keys (Ctrl+Alt+S at first)"), qsTr("The screen freezes. Drag over an area, draw if you like, then press Capture")], [qsTr("Take a screenshot"), qsTr("The same, from the palette"), "Take a screenshot"], ["V P H L A R O T C S B E", qsTr("One key picks a drawing tool: select, pen, highlighter, line, arrow, rectangle, ellipse, text, callout, steps, blur, eraser")], [qsTr("Scroll, under the area"), qsTr("Scrolls the page down and joins it into one tall picture")], [qsTr("Screenshots and recordings"), qsTr("Your captures in a grid, newest first; date:today or date:week, Enter copies the picture"), "Screenshots and recordings"], [qsTr("Copy the newest screenshot"), qsTr("Puts the last picture on the clipboard"), "Copy the newest screenshot"]],
            tips: [qsTr("The picture is on your clipboard and in Pictures/Screenshots."), qsTr("A double-click on the area captures it, if nothing is drawn yet."), qsTr("To hide a password or a name, use a solid rectangle, not blur.")],
            limits: [qsTr("Scrolling screenshots were checked in a headless GNOME 50, not by hand.")]
        },
        {
            id: "recording",
            tint: "#D70015",
            icon: "film",
            name: qsTr("Screen recording"),
            description: qsTr("Record an area, a screen or a window, with the webcam and sound, pause and drawing."),
            system: false,
            setting: "recordingEnabled",
            shortcut: "capture-record",
            needs: "",
            online: "",
            pictures: [],
            uses: [[qsTr("The recording keys (Ctrl+Alt+R at first)"), qsTr("Choose what to record and press Start. The same keys stop it")], [qsTr("Record the screen"), qsTr("The same, from the palette"), "Record the screen"]],
            tips: [qsTr("Videos are MP4 files in Videos/Screencasts. Sound only is an M4A file."), qsTr("Webcam, microphone and the computer's sound are off until you turn each one on."), qsTr("Pictures such as a logo can go on the video, for one recording.")],
            limits: [qsTr("Tested with stand-in devices; a real webcam and microphone are not tested.")]
        },
        {
            id: "reader",
            tint: "#00A3A3",
            icon: "text",
            name: qsTr("Text from pictures"),
            description: qsTr("Copy text, QR codes and barcodes from the screen and from pictures."),
            system: false,
            setting: "readerEnabled",
            shortcut: "read-text",
            needs: qsTr("Tesseract for text, zbarimg for codes. Both are free and run on this computer"),
            online: "",
            pictures: [],
            uses: [[qsTr("The text keys (Ctrl+Alt+O at first)"), qsTr("The screen freezes. Drag over the text; it is on your clipboard when the screen comes back")], [qsTr("Copy text from the screen"), qsTr("The same, from the palette"), "Copy text from the screen"], [qsTr("A picture, then Ctrl+K"), qsTr("Copy the text in it: in Screenshots and recordings, in the clipboard history, and under File tools for a picture file")], [qsTr("Copy text, in the image editor"), qsTr("Copies the text in the open picture")], ["text:invoice", qsTr("Finds screenshots and copied pictures by their text, once you turn that on below")]],
            tips: [qsTr("No picture is saved when you copy text from the screen."), qsTr("A link in a code is shown first. Daylayer opens it only when you choose that.")],
            limits: [qsTr("Tested with stand-ins for Tesseract and zbarimg, not with the real programs yet.")]
        },
        {
            id: "dictation",
            tint: "#FF6482",
            icon: "microphone",
            name: qsTr("Dictation"),
            description: qsTr("Speak, and Daylayer types it. Your voice stays on this computer."),
            system: false,
            setting: "dictationEnabled",
            shortcut: "dictate",
            needs: qsTr("Whisper (whisper-cli or whisper) and a speech model. The GNOME extension, to type into other apps"),
            online: qsTr("Only to download a speech model, when you press Download below. What you say never leaves this computer."),
            pictures: [],
            uses: [[qsTr("The dictation keys (Ctrl+Alt+M at first)"), qsTr("Press once and speak, press again to finish. The text goes into the app you were in")], [qsTr("Dictate, or finish dictating"), qsTr("The same, from the palette"), "Dictate"], [qsTr("Dictate a note"), qsTr("Adds a line to Daylayer notes.md, in Documents"), "Dictate a note"], [qsTr("Past dictations"), qsTr("The last text, or your history if you keep one"), "Past dictations"]],
            tips: [qsTr("The cross on the pill cancels and forgets what was said."), qsTr("It stops by itself after 20 minutes."), qsTr("Holding a key to talk, or pressing one twice, is not possible: Daylayer does not listen to your keyboard.")],
            limits: [qsTr("Tested with stand-ins for the microphone and Whisper, not with a real voice yet.")]
        },
        {
            id: "docker",
            tint: "#2496ED",
            icon: "layers",
            name: qsTr("Docker"),
            description: qsTr("List, start and stop containers."),
            system: false,
            setting: "dockerEnabled",
            needs: qsTr("Docker"),
            online: "",
            pictures: [],
            uses: [[qsTr("Docker containers"), qsTr("Logs, start, stop, restart"), "Docker containers"]],
            tips: [],
            limits: []
        },
        {
            id: "terminal",
            tint: "#3A3A3C",
            icon: "keyboard",
            name: qsTr("Terminal"),
            description: qsTr("Run a command after >, SSH hosts, scripts and installing packages."),
            system: false,
            setting: "terminalEnabled",
            needs: "",
            online: "",
            pictures: [],
            uses: [["> git status", qsTr("Runs a command. No shell syntax such as pipes"), "> git status"], [qsTr("A host name"), qsTr("SSH hosts from ~/.ssh/config")], [qsTr("Install software"), qsTr("Search packages and install one in a terminal"), "Install software"]],
            tips: [qsTr("Your own scripts show up in the palette too. See Build for Daylayer in the guide.")],
            limits: []
        },
        {
            id: "developer",
            tint: "#30B0C7",
            icon: "text",
            name: qsTr("Developer tools"),
            description: qsTr("Ports, programs, services, Git projects, text tools and a colour picker."),
            system: false,
            setting: "developerEnabled",
            needs: "",
            online: "",
            pictures: ["palette-text.png"],
            uses: [[qsTr("Projects"), qsTr("Your Git projects; open one in an editor or terminal"), "Projects"], [qsTr("Network ports in use"), qsTr("What listens on a port, and a way to stop it"), "Network ports in use"], [qsTr("Background services"), qsTr("Your own systemd services"), "Background services"], ["json, jwt, base64, sha256 …", qsTr("Read or change text"), "base64 hello"], [qsTr("Selected text, then Ctrl+T"), qsTr("Clean up, change case, sort, format JSON, count words, QR code and more")]],
            tips: [qsTr("The result goes to the clipboard. Press Ctrl+V to paste it.")],
            limits: []
        },
        {
            id: "clipboard",
            tint: "#34C759",
            icon: "clipboard",
            name: qsTr("Clipboard history"),
            description: qsTr("Find text and pictures you copied before, pin them, and copy them again."),
            system: false,
            setting: "clipboardEnabled",
            shortcut: "clipboard",
            needs: qsTr("The GNOME extension, to have everything you copy"),
            online: "",
            pictures: [],
            uses: [[qsTr("The clipboard keys (Ctrl+Alt+V at first)"), qsTr("A small window with the history, at your text cursor. Enter types a text clip in, with the GNOME extension; otherwise it copies")], [qsTr("Clipboard history"), qsTr("The same, from the palette"), "Clipboard history"], ["Ctrl+P", qsTr("Pins the chosen clip; the star does too")], ["Delete", qsTr("Removes it; the bin does too")], ["Ctrl+K", qsTr("More for the chosen clip: copy, name it, edit then paste, save as a snippet, paste one after another, delete the last minutes, hour or day")], ["Shift+Enter", qsTr("Gathers several clips; Enter then pastes them together, one per line")], ["Ctrl+Enter", qsTr("Copies, with the formatting it was copied with, in place of typing in; or the other way round when Enter copies (a setting)")], ["Ctrl+1 … Ctrl+9", qsTr("Picks one of the first nine")]],
            tips: [qsTr("Pinned clips stay until you unpin them, past the number of clips and days."), qsTr("Passwords that a password manager copies are left out."), qsTr("Turning the history off forgets everything in it.")],
            limits: [qsTr("Pictures with the GNOME extension were not tested yet.")]
        },
        {
            id: "windows",
            tint: "#A2845E",
            icon: "monitor",
            name: qsTr("Windows"),
            description: qsTr("Switch, move and tile windows, drag them into layouts, and open whole workspaces."),
            system: false,
            setting: "windowsEnabled",
            needs: qsTr("The GNOME extension"),
            online: "",
            pictures: [],
            uses: [[qsTr("A window's title, or Switch windows"), qsTr("Goes to that window")], ["window", qsTr("Halves, quarters, thirds, fourths, sixths, centre, maximise height or width, edges, exact size, restore, other workspaces and screens"), "window"], [qsTr("Left half, twice"), qsTr("Two thirds, then one third")], [qsTr("New window command"), qsTr("Your own size and place, such as 50% x 100% right"), "New window command"], [qsTr("Save what's open as a workspace"), qsTr("Opens those apps and puts them back in place later"), "workspace"], [qsTr("Super+Z, once you turn on Daylayer's shortcuts below"), qsTr("Choose a layout and a place, then what goes beside it"), "Choose a layout"], [qsTr("Drag a window to a side of the screen, or hold Ctrl while dragging"), qsTr("Places appear there, once you turn on Arrange windows by mouse below")], [qsTr("Right-click a title bar, or the icon in the top bar"), qsTr("Places and layouts to click, with the same switch")], [qsTr("Next window of the same app"), qsTr("Goes through its windows"), "Next window"], [qsTr("Window keys of another app"), qsTr("The keys of Daylayer, Rectangle, Magnet, Spectacle or Windows, set only when you say so"), "Window keys"], [qsTr("Show the desktop"), qsTr("Also: hide other windows, quit all apps, dismiss notifications"), "Show the desktop"]],
            tips: [qsTr("A window command works on the window that you used last. Give the ones you use most a shortcut.")],
            limits: []
        },
        {
            id: "desktops",
            tint: "#64D2FF",
            icon: "layers",
            name: qsTr("Desktops"),
            description: qsTr("GNOME's desktops by mouse: small desktops where you want them, names, hot corners and scrolling."),
            system: false,
            setting: "desktopsEnabled",
            needs: qsTr("The GNOME extension"),
            online: "",
            pictures: [],
            uses: [[qsTr("Scroll on the top bar"), qsTr("The desktop before or after, with its name")], [qsTr("Drag in the overview"), qsTr("Windows from one small desktop to another; a desktop by its name to another place")], [qsTr("Push the pointer into a corner"), qsTr("The overview, the apps, the desktop, the palette or a command")]],
            tips: [qsTr("Turn it off and GNOME is as it was.")],
            limits: [qsTr("It is new and was not tried by hand yet.")]
        },
        {
            id: "gestures",
            tint: "#BF5AF2",
            icon: "select",
            name: qsTr("Gestures"),
            description: qsTr("Choose what three and four fingers do on the touchpad."),
            system: false,
            setting: "gesturesEnabled",
            needs: qsTr("The GNOME extension and a touchpad"),
            online: "",
            pictures: [],
            uses: [[qsTr("Swipe with three or four fingers"), qsTr("Desktops, windows, the overview, sound, brightness or a command")], [qsTr("Swipe down, wait, then to the side"), qsTr("Snaps the window to that half, once you choose it")], [qsTr("Pinch, tap or rest"), qsTr("Any action or command")]],
            tips: [qsTr("All gestures are GNOME's own until you change one.")],
            limits: [qsTr("It is new and was not tried on a touchpad yet. Going back, forward and through tabs is not possible: it would need made-up key presses.")]
        },
        {
            id: "look",
            tint: "#FF375F",
            icon: "theme",
            name: qsTr("Customise"),
            description: qsTr("Change how the desktop looks: whole looks, colours, wallpaper, dock, top bar, blur, themes and fonts."),
            system: false,
            setting: "lookEnabled",
            needs: qsTr("The GNOME extension, for the top bar, blur, the dock's corners and growing icons, shell themes and animation speed"),
            online: "",
            pictures: [],
            uses: [[qsTr("Customise the desktop"), qsTr("Opens the window with a drawing of your desktop and all pages"), "Customise the desktop"], [qsTr("Looks"), qsTr("Changes everything with one press, saves your own look, and shares it as a file")], [qsTr("Ctrl+Z in the window"), qsTr("Takes the last change back")], [qsTr("Put everything back"), qsTr("Every setting as it was before Daylayer changed it")]],
            tips: [qsTr("Changes take effect at once. Try a look, then undo it."), qsTr("Blur costs power. It rests on battery unless you change that."), qsTr("Workspaces, tiling and hot corners are on the Windows page.")],
            limits: [qsTr("Not tested by hand yet."), qsTr("Newer GNOME apps ignore GTK themes and follow only the mode and the accent colour."), qsTr("What the GNOME extension does lasts while Daylayer runs.")]
        },
        {
            id: "monitor",
            tint: "#30B158",
            icon: "monitor",
            name: qsTr("Monitor"),
            description: qsTr("How busy the computer is, what makes it busy, and a way to end that."),
            system: false,
            setting: "monitorEnabled",
            needs: "",
            online: "",
            pictures: [],
            uses: [[qsTr("Resource monitor"), qsTr("A window with the processor, memory, graphics, disks, network, battery and all programs"), "Resource monitor"], [qsTr("Processes, then a program"), qsTr("What it is, its folder, and ending it after a question")], [qsTr("Numbers in the top bar"), qsTr("Processor, memory, temperature or network, once you turn them on below. A click opens the monitor")]],
            tips: [qsTr("It reads nothing while its window is closed and no number of it is on the desktop or in the top bar.")],
            limits: [qsTr("Not tested by hand yet."), qsTr("Graphics cards of Intel and some others tell their use only to administrators; Daylayer does not ask for that.")]
        },
        {
            id: "desktopWidgets",
            tint: "#E0A800",
            icon: "note",
            name: qsTr("Desktop widgets"),
            description: qsTr("Sticky notes, clocks, a calculator and more on the desktop, below your windows."),
            system: false,
            setting: "desktopWidgetsEnabled",
            needs: qsTr("The GNOME extension"),
            online: qsTr("Only a weather widget with a place: its name goes to open-meteo.com every half hour while the widget is in sight."),
            pictures: [],
            uses: [[qsTr("Edit widgets, or a right-click on a widget"), qsTr("Add widgets, move them, change their size, remove them"), "Edit widgets"], [qsTr("New sticky note on the desktop"), qsTr("A note to write on at once. Its text is a file in your notes folder"), "New sticky note"], [qsTr("Show widgets above the windows"), qsTr("For a moment, until you press Escape. Give it a shortcut below"), "Show widgets"]],
            tips: [qsTr("Lock the widgets when they are where you want them.")],
            limits: [qsTr("Not tested by hand yet.")]
        },
        {
            id: "web",
            tint: "#32ADE6",
            icon: "link",
            name: qsTr("Web"),
            description: qsTr("Web search, sites, quick links, bookmarks, currency, crypto, weather, word meanings and translation."),
            system: false,
            setting: "webEnabled",
            needs: "",
            online: qsTr("Only when you press Enter on a row that says so: your search engine, the European Central Bank for money, Coinbase for crypto, open-meteo.com for weather, dictionaryapi.dev for words, MyMemory (mymemory.translated.net) for translations, which gets the text. Icons and pictures of websites and translation while you type are off until you turn them on below."),
            pictures: ["palette-sites.png"],
            uses: [[qsTr("?? and your words"), qsTr("A web search"), "?? "], ["!yt lofi", qsTr("Searches one site. ! alone lists them all"), "!yt lofi"], ["20 usd in eur", qsTr("Money"), "20 usd in eur"], ["weather delhi", qsTr("The weather"), "weather delhi"], ["define serendipity", qsTr("What a word means"), "define serendipity"], ["hello in german", qsTr("A translation. Set the usual languages below"), "hello in german"], ["1 btc in usd", qsTr("Crypto"), "1 btc in usd"], [qsTr("Translate"), qsTr("A window with the text and its translation side by side. Save a pair of languages as a command of its own"), "Translate"], [qsTr("Browser history"), qsTr("Pages you visited, once you turn it on below"), "Browser history"], [qsTr("New quick link"), qsTr("An address or folder with a name; {query} takes your words"), "New quick link"]],
            tips: [],
            limits: []
        },
        {
            id: "browser",
            tint: "#34A0A4",
            icon: "link",
            name: qsTr("Browser"),
            description: qsTr("Open tabs in the palette, websites that rest in focus time, and pages for your AI."),
            system: false,
            setting: "browserEnabled",
            needs: qsTr("Daylayer's extension in Chrome, Chromium, Edge, Brave, Vivaldi or Firefox. You load it yourself, see below"),
            online: qsTr("Never by itself. The extension talks only to Daylayer on this computer. A page you ask the AI about goes to the AI you chose."),
            pictures: [],
            uses: [[qsTr("Open tabs"), qsTr("Search the tabs of all connected browsers. Enter goes to one, Ctrl+K copies its address, closes it or makes a quick link"), "Open tabs"], [qsTr("New quick link from the browser's tab"), qsTr("With the title and address of the page in front filled in"), "New quick link from the browser"], [qsTr("Ask AI about the page in the browser"), qsTr("Its text, or what is selected in it, waits as a card for your question"), "Ask AI about the page"], [qsTr("Summarise the page in the browser"), qsTr("Sends the page at once to the AI named in the row"), "Summarise the page"], [qsTr("Focus time"), qsTr("Websites of your choice rest until the round is over"), "Focus time"], [qsTr("Daylayer's button in the browser"), qsTr("Opens the palette with the page as a card")]],
            tips: [qsTr("Private windows are never seen: the extension does not run in them.")],
            limits: [qsTr("Only the logic was tested. No browser was tried yet.")]
        },
        {
            id: "ai",
            tint: "#BF5AF2",
            icon: "emoji",
            name: qsTr("AI answers"),
            description: qsTr("Ask an AI, chat with it and let it work on your text. No subscription is needed: free models run on your computer."),
            system: false,
            setting: "aiEnabled",
            needs: qsTr("One of: Ollama, another server on your computer such as LM Studio, Claude Code with your own account, or a service with your own key. Some of those have a free tier."),
            online: qsTr("Only when you ask, and only to the model you chose. Each row and chat says where your text goes. With a model on your computer it goes nowhere."),
            pictures: [],
            uses: [[qsTr("ask and your question"), qsTr("The answer as it is written. Type on for a follow-up, Ctrl+J goes on in the chat window"), "ask "], [qsTr("AI chat"), qsTr("A window with your chats, which you can search, name and pin"), "AI chat"], [qsTr("An AI command, such as Fix spelling and grammar"), qsTr("Shows the selected or copied text it will send and where, then the answer"), "Fix spelling"], [qsTr("Quick Fix the selected text"), qsTr("Sends the selected text at once and shows what changed. Enter types it back. Give it a key"), "Quick Fix"], [qsTr("Ask AI about an area of the screen"), qsTr("Also the window in front, the whole screen, a file or the selected text"), "Ask AI about"], [qsTr("Selected text, then Ctrl+T"), qsTr("All AI commands that work on a text")]],
            tips: [qsTr("The AI gets only what you write and attach, until you turn on tools below. Cards show what will be sent. Then @ and a name in a chat chooses one, such as @notes."), qsTr("Make your own AI commands below, with {selection}, {clipboard} and {argument}. Each can have its own keys.")],
            limits: [qsTr("Ollama and the online services were tried only against a stand-in, not the real ones."), qsTr("Claude Code answers without tools. Signing in to an MCP server in the browser was tried with no real server yet.")]
        },
        {
            id: "calendar",
            tint: "#FF3B30",
            icon: "calendar",
            name: qsTr("Calendar"),
            description: qsTr("Your schedule, the next meeting and its call, new events and free times."),
            system: false,
            setting: "calendarEnabled",
            needs: qsTr("Calendars in GNOME (Settings, Online Accounts) or an .ics file"),
            online: "",
            pictures: [],
            uses: [[qsTr("My schedule"), qsTr("The next meeting, then every day with events; type a title, a place or a person"), "My schedule"], [qsTr("Enter on a meeting"), qsTr("Joins its call from an hour before the start; earlier it shows the details")], [qsTr("A meeting, then Ctrl+K"), qsTr("Join, copy the link or the details, open in the calendar app, email everyone invited")], [qsTr("Shortly before a meeting"), qsTr("It is on top of the empty palette; Enter joins")], [qsTr("New event"), qsTr("Type “Lunch with Sam tomorrow 13:00”. It opens in your calendar app, or goes into a calendar after you confirm"), "New event"], [qsTr("Copy my free times"), qsTr("Free hours of the next five weekdays, to paste in a message"), "Copy my free times"]],
            tips: [qsTr("Meet, Zoom, Teams, Webex, Jitsi and other calls are found in an event's link, place or notes."), qsTr("Daylayer never joins by itself. It reads your calendars only while this is on, and keeps nothing on disk.")],
            limits: [qsTr("Checked against a test calendar, not yet by hand with an online account or GNOME Calendar.")]
        },
        {
            id: "widgets",
            tint: "#64D2FF",
            icon: "layers",
            name: qsTr("Cards"),
            description: qsTr("A row of up to four small cards above the empty palette: next event, music, focus time and more."),
            system: false,
            setting: "widgetsEnabled",
            needs: qsTr("The feature that a card belongs to: Calendar, System commands, Everyday tools, Web or Calculator"),
            online: qsTr("Only the weather card: it sends the place you name to open-meteo.com when the palette opens, at most every half hour. The other cards never."),
            pictures: [],
            uses: [["↑", qsTr("From the first result, goes up to the cards")], ["← →", qsTr("The card before or after")], [qsTr("Enter, or Space for music"), qsTr("What the card does: join, play or pause, open its page")], ["Ctrl+K", qsTr("Everything the card can do, such as the next song")]],
            tips: [qsTr("The cards go while you type, and stay hidden in the compact palette until you press Down.")],
            limits: [qsTr("Checked in tests without a screen, not yet by hand.")]
        },
        {
            id: "everyday",
            tint: "#F5A300",
            icon: "check",
            name: qsTr("Everyday tools"),
            description: qsTr("Emoji, snippets, timers, reminders, keep awake, focus time, to-do list and notes."),
            system: false,
            setting: "everydayEnabled",
            shortcut: "emoji",
            needs: "",
            online: "",
            pictures: ["palette-emoji.png"],
            uses: [[qsTr("The emoji keys (Ctrl+Alt+E at first)"), qsTr("A small window with emoji by group, at your text cursor. Enter types the emoji in, with the GNOME extension; otherwise it copies")], [qsTr("Emoji and symbols"), qsTr("The same, from the palette"), "Emoji and symbols"], ["timer 10 min tea", qsTr("A notification in ten minutes"), "timer 10 min tea"], ["remind me at 17:30 to call", qsTr("A notification at that time"), "remind me at 17:30 to call"], ["todo buy milk", qsTr("A line in To-do list"), "todo buy milk"], ["note an idea", qsTr("A line in Daylayer notes.md, in Documents"), "note an idea"], [qsTr("Focus time"), qsTr("Notifications off and chosen apps closed, with a timer bar. Type 50 write the report, until 16:30, or 4x25 for rounds with breaks"), "Focus time"], [qsTr("New snippet"), qsTr("Text you use often"), "New snippet"], [qsTr("Snippets"), qsTr("The snippets tab of the same window; Enter types one in"), "Snippets"], [qsTr("A snippet's keyword, in any app"), qsTr("Puts the snippet in, once you turn it on below; needs the GNOME extension")], [qsTr("Shift+Enter"), qsTr("Gathers several emoji; Enter then puts all of them in")], [qsTr("The hand at the top right"), qsTr("A skin tone for every emoji that takes one")], [qsTr("An emoji, then Ctrl+K"), qsTr("Another skin tone for this one, pin it, your own search words, copy its name or code point")], [qsTr("Ctrl+Plus, Ctrl+Minus"), qsTr("Larger or smaller emoji")], [qsTr("The clock group"), qsTr("Pinned and most used emoji first")]],
            tips: [qsTr("Reminders come back after a restart, while Daylayer runs.")],
            limits: []
        },
        {
            id: "notes",
            tint: "#FFB300",
            icon: "note",
            name: qsTr("Notes"),
            description: qsTr("Pages, to-do lists, code and any text file, in tabs. All of it stays ordinary files in a folder of yours."),
            system: false,
            setting: "notesEnabled",
            needs: qsTr("The GNOME extension, for the small window to stay over others"),
            online: "",
            pictures: [],
            uses: [[qsTr("Show or hide notes"), qsTr("Opens the window with the last note. Give it keys below to have it at hand"), "Show or hide notes"], [qsTr("New note"), qsTr("An empty note. It is saved as you type"), "New note"], [qsTr("Today's note"), qsTr("One note for each day"), "Today's note"], [qsTr("Search notes"), qsTr("Words in the title or the text"), "Search notes"], [qsTr("Selected text, then Add to a note"), qsTr("Puts the selected or copied text at the end of a note"), "Add to a note"], ["Ctrl+P", qsTr("All pages: search, open, rename, delete. Pages can hold other pages")], ["Ctrl+Shift+N", qsTr("A new page of a type: to-do, Markdown, plain text, code, JSON or a template")], ["Ctrl+O, Ctrl+S", qsTr("Opens and saves any text file. Dropping a file on the window opens it too")], ["Ctrl+F, Ctrl+H", qsTr("Finds, and replaces")], ["F11", qsTr("The full window, or the small one over the others")], ["Ctrl+1 … Ctrl+9", qsTr("Opens a pinned note. Ctrl+Shift+P pins one")], ["/", qsTr("Headings, lists, tasks, boxes, tables, code, pictures, dates and reminders")], ["Ctrl+B, Ctrl+I, Ctrl+L", qsTr("Bold, italic, a link. Ctrl+K lists the others with their keys")], ["Ctrl+Enter", qsTr("Ticks a task, or makes the line one")], ["Alt+Up, Alt+Down", qsTr("Moves the line")]],
            tips: [qsTr("Notes are ordinary .md files, so other editors and your own backup or sync can use them."), qsTr("Type [[ to link to a page. When you rename one, Daylayer offers to change the links to it."), qsTr("Files from other folders are written only when you save them. Until then your changes are kept beside them, also after a restart."), qsTr("If another program changes a note while you type in it, both versions are kept."), qsTr("Without the GNOME extension, press Alt+Space in the window and choose Always on Top.")],
            limits: [qsTr("Notes were not tested by hand yet."), qsTr("Printing is not possible yet.")]
        },
        {
            id: "extensions",
            tint: "#30B0C7",
            icon: "grid",
            name: qsTr("Extension store"),
            description: qsTr("Extensions that other people made, and the ones you write yourself."),
            system: false,
            setting: "extensionsEnabled",
            needs: qsTr("The program bubblewrap (bwrap), for the sandbox that extensions run in"),
            online: qsTr("The store's list is downloaded when you open this page, and a package when you install it. An extension uses the network only if its page says so."),
            pictures: [],
            uses: [[qsTr("Extension store"), qsTr("This page"), "Extension store"], [qsTr("The name of an extension's command"), qsTr("Opens it in the palette. Its program runs only while you use it")], ["daylayer extension new my-extension", qsTr("In a terminal: a folder to start your own from. Then Load a folder below")]],
            tips: [qsTr("An extension sees only the folders that its page names, and nothing of your other apps."), qsTr("Your own cards can come from extensions: choose them on the Cards page.")],
            limits: [qsTr("The store is not open yet. Extensions work from a folder on your computer."), qsTr("Extensions were not tested by hand yet.")]
        }
    ]

    function find(id: string): var {
        return all.find(e => e.id === id) || null;
    }
}
