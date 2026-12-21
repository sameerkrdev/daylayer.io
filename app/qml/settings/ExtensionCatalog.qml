// SPDX-License-Identifier: GPL-3.0-or-later
// The built-in extensions (ADR 0012), with what the store and its detail pages show about them.
// The texts follow the user guide in site/. Each entry:
//   id; icon; name; description: one line; system: on at first; setting: its Preferences switch;
//   page: a settings page shown on its detail page, or ""; needs: what else it needs, or "";
//   online: what goes online and when, or ""; pictures: qrc URLs (.gif and .webp move);
//   uses: [what to type or search, what you get]; tips: sentences; limits: what is not tested;
//   settings: [{title, value: the value at first, about}] in Settings, Command palette.
pragma Singleton

import QtQuick

QtObject {
    readonly property string pictures: "qrc:/daylayer/extensions/"

    readonly property var all: [
        {
            id: "apps",
            icon: "grid",
            name: qsTr("Apps"),
            description: qsTr("Start, uninstall and open files with installed apps."),
            system: true,
            setting: "appsEnabled",
            page: "",
            needs: "",
            online: "",
            pictures: [],
            uses: [["vsc", qsTr("Visual Studio Code: names do not have to be exact")], [qsTr("An app, then Ctrl+K"), qsTr("Open with arguments, add to favourites, set an alias or keys, add to a group, uninstall")]],
            tips: [qsTr("What you use most comes first."), qsTr("A group starts several apps, files or links at once. Press Ctrl+K on the first one and choose Add to a group.")],
            limits: [],
            settings: []
        },
        {
            id: "files",
            icon: "folder",
            name: qsTr("Files"),
            description: qsTr("Find files and folders, recent files and paths such as ~/."),
            system: true,
            setting: "filesEnabled",
            page: "",
            needs: "",
            online: "",
            pictures: [],
            uses: [[qsTr("Part of a name"), qsTr("Files and folders anywhere in your home folder and on drives; Ctrl+Space shows a preview")], ["~/  /", qsTr("Browse folders")], [qsTr("Search inside files"), qsTr("Words in documents, from GNOME's own index")], [qsTr("Recent files"), qsTr("What you opened lately")], [qsTr("A file, then Ctrl+K"), qsTr("Open with, rename, move, compress, convert pictures and videos, move to trash")]],
            tips: [qsTr("Converting makes a new file beside the old one. Nothing is overwritten.")],
            limits: [qsTr("Video needs ffmpeg, and joining PDFs needs pdfunite. Those two are not tested yet.")],
            settings: [
                {
                    title: qsTr("Files"),
                    value: qsTr("On"),
                    about: qsTr("File names in the results, hidden ones too, from your home folder and mounted drives. Names are read when you search and stay in memory.")
                },
                {
                    title: qsTr("Search the whole computer"),
                    value: qsTr("Off"),
                    about: qsTr("Also /etc, /usr and the other system folders.")
                },
                {
                    title: qsTr("Leave out system and build files"),
                    value: qsTr("On"),
                    about: qsTr("Build output and packages such as node_modules, .git and caches, programs' own data, the trash, Windows and macOS system folders on drives, and files such as *.pyc and Thumbs.db.")
                },
                {
                    title: qsTr("Also leave out"),
                    value: qsTr("Nothing"),
                    about: qsTr("One per line: a name, left out everywhere, a path such as ~/Videos, or a name ending such as *.log.")
                }
            ]
        },
        {
            id: "systemSettings",
            icon: "sliders",
            name: qsTr("System settings"),
            description: qsTr("Open a page of the system settings."),
            system: true,
            setting: "systemSettingsEnabled",
            page: "",
            needs: "",
            online: "",
            pictures: [],
            uses: [[qsTr("privacy, wi-fi, display…"), qsTr("That page of the system settings")]],
            tips: [],
            limits: [],
            settings: []
        },
        {
            id: "systemCommands",
            icon: "power",
            name: qsTr("System commands"),
            description: qsTr("Lock, sleep, sound, dark mode, media, Wi-Fi, Bluetooth and this computer's facts."),
            system: true,
            setting: "systemCommandsEnabled",
            page: "",
            needs: "",
            online: "",
            pictures: [],
            uses: [[qsTr("lock, sleep, restart, dark mode, mute…"), qsTr("Does it; the ones you cannot take back ask first")], [qsTr("Wi-Fi networks"), qsTr("Join or leave a network")], [qsTr("Bluetooth devices"), qsTr("Connect or disconnect")], [qsTr("Sound devices"), qsTr("Choose the speaker and microphone")], [qsTr("Now playing"), qsTr("Play, pause and skip")], [qsTr("About this computer"), qsTr("Memory, disk, battery and address")]],
            tips: [],
            limits: [qsTr("Listing is tested. Connecting, switching and stopping are not tested yet.")],
            settings: []
        },
        {
            id: "calculator",
            icon: "calculator",
            name: qsTr("Calculator and clock"),
            description: qsTr("Sums, units, number bases, dates and time zones."),
            system: true,
            setting: "calculatorEnabled",
            page: "",
            needs: "",
            online: "",
            pictures: ["palette-answer.png"],
            uses: [["12% of 80 + 10", "19.6"], ["10 km in miles", qsTr("Another unit")], ["255 in hex", qsTr("Another number base")], ["time in tokyo", qsTr("The time elsewhere")], ["days until 25 dec", qsTr("A number of days")], ["unix 1700000000", qsTr("A date")]],
            tips: [qsTr("Enter copies the answer."), qsTr("Calculator history lists your past answers.")],
            limits: [],
            settings: []
        },
        {
            id: "screenshot",
            icon: "camera",
            name: qsTr("Screenshot"),
            description: qsTr("Select an area, mark it up, then copy or save it. Also tall pages, by scrolling."),
            system: false,
            setting: "screenshotEnabled",
            page: "screenshot",
            needs: "",
            online: "",
            pictures: [],
            uses: [[qsTr("The screenshot keys (Ctrl+Alt+S at first)"), qsTr("The screen freezes. Drag over an area, draw if you like, then press Capture")], [qsTr("Take a screenshot"), qsTr("The same, from the palette")], ["V P H L A R O T C S B E", qsTr("One key picks a drawing tool: select, pen, highlighter, line, arrow, rectangle, ellipse, text, callout, steps, blur, eraser")], [qsTr("Scroll, under the area"), qsTr("Scrolls the page down and joins it into one tall picture")]],
            tips: [qsTr("The picture is on your clipboard and in Pictures/Screenshots."), qsTr("A double-click on the area captures it, if nothing is drawn yet."), qsTr("To hide a password or a name, use a solid rectangle, not blur.")],
            limits: [qsTr("Scrolling screenshots were checked in a headless GNOME 50, not by hand.")],
            settings: []
        },
        {
            id: "recording",
            icon: "film",
            name: qsTr("Screen recording"),
            description: qsTr("Record an area, a screen or a window, with the webcam and sound, pause and drawing."),
            system: false,
            setting: "recordingEnabled",
            page: "recording",
            needs: "",
            online: "",
            pictures: [],
            uses: [[qsTr("The recording keys (Ctrl+Alt+R at first)"), qsTr("Choose what to record and press Start. The same keys stop it")], [qsTr("Record the screen"), qsTr("The same, from the palette")]],
            tips: [qsTr("Videos are MP4 files in Videos/Screencasts. Sound only is an M4A file."), qsTr("Webcam, microphone and the computer's sound are off until you turn each one on."), qsTr("Pictures such as a logo can go on the video, for one recording.")],
            limits: [qsTr("Tested with stand-in devices; a real webcam and microphone are not tested.")],
            settings: []
        },
        {
            id: "docker",
            icon: "layers",
            name: qsTr("Docker"),
            description: qsTr("List, start and stop containers."),
            system: false,
            setting: "dockerEnabled",
            page: "",
            needs: qsTr("Docker"),
            online: "",
            pictures: [],
            uses: [[qsTr("Docker containers"), qsTr("Logs, start, stop, restart")]],
            tips: [],
            limits: [],
            settings: []
        },
        {
            id: "terminal",
            icon: "keyboard",
            name: qsTr("Terminal"),
            description: qsTr("Run a command after >, SSH hosts, scripts and installing packages."),
            system: false,
            setting: "terminalEnabled",
            page: "",
            needs: "",
            online: "",
            pictures: [],
            uses: [["> git status", qsTr("Runs a command. No shell syntax such as pipes")], [qsTr("A host name"), qsTr("SSH hosts from ~/.ssh/config")], [qsTr("Install software"), qsTr("Search packages and install one in a terminal")]],
            tips: [qsTr("Your own scripts show up in the palette too. See Build for Daylayer in the guide.")],
            limits: [],
            settings: []
        },
        {
            id: "developer",
            icon: "text",
            name: qsTr("Developer tools"),
            description: qsTr("Ports, programs, services, Git projects, text tools and a colour picker."),
            system: false,
            setting: "developerEnabled",
            page: "",
            needs: "",
            online: "",
            pictures: ["palette-text.png"],
            uses: [[qsTr("Projects"), qsTr("Your Git projects; open one in an editor or terminal")], [qsTr("Network ports in use"), qsTr("What listens on a port, and a way to stop it")], [qsTr("Background services"), qsTr("Your own systemd services")], ["json, jwt, base64, sha256 …", qsTr("Read or change text")], [qsTr("Selected text, then Ctrl+T"), qsTr("Clean up, change case, sort, format JSON, count words, QR code and more")]],
            tips: [qsTr("The result goes to the clipboard. Press Ctrl+V to paste it.")],
            limits: [],
            settings: []
        },
        {
            id: "clipboard",
            icon: "clipboard",
            name: qsTr("Clipboard history"),
            description: qsTr("Find text and pictures you copied before, pin them, and copy them again."),
            system: false,
            setting: "clipboardEnabled",
            page: "",
            shortcut: "clipboard",
            needs: qsTr("The GNOME extension, to have everything you copy"),
            online: "",
            pictures: [],
            uses: [[qsTr("The clipboard keys (Ctrl+Alt+V at first)"), qsTr("A small window with the history, at your text cursor. Enter types a text clip in, with the GNOME extension; otherwise it copies")], [qsTr("Clipboard history"), qsTr("The same, from the palette")], ["Ctrl+P", qsTr("Pins the chosen clip; the star does too")], ["Delete", qsTr("Removes it; the bin does too")]],
            tips: [qsTr("Pinned clips stay until you unpin them, past the number of clips and days."), qsTr("Passwords that a password manager copies are left out."), qsTr("Turning the history off forgets everything in it.")],
            limits: [qsTr("Pictures with the GNOME extension were not tested yet.")],
            settings: [
                {
                    title: qsTr("Clipboard history"),
                    value: qsTr("Off"),
                    about: qsTr("Remember copied text and pictures. Without the GNOME extension, only what is on the clipboard when a Daylayer window opens.")
                },
                {
                    title: qsTr("Keep it after a restart"),
                    value: qsTr("Off"),
                    about: qsTr("Saves the history in Daylayer's data folder, where only you can read it. While it is off, pictures wait in a folder that is gone when you log out.")
                },
                {
                    title: qsTr("Clips kept"),
                    value: "100",
                    about: qsTr("The oldest go when there are more, pinned ones aside.")
                },
                {
                    title: qsTr("Days kept"),
                    value: "30",
                    about: qsTr("Older clips go, pinned ones aside. 0 keeps them for as long as there is room.")
                }
            ]
        },
        {
            id: "windows",
            icon: "monitor",
            name: qsTr("Windows"),
            description: qsTr("Switch, move and tile windows."),
            system: false,
            setting: "windowsEnabled",
            page: "",
            needs: qsTr("The GNOME extension"),
            online: "",
            pictures: [],
            uses: [[qsTr("A window's title, or Switch windows"), qsTr("Goes to that window")], ["window", qsTr("Halves, quarters, thirds, centre, maximise, full screen, other workspaces and screens")]],
            tips: [qsTr("A window command works on the window that you used last. Give the ones you use most a shortcut.")],
            limits: [],
            settings: []
        },
        {
            id: "web",
            icon: "link",
            name: qsTr("Web"),
            description: qsTr("Web search, sites, quick links, bookmarks, currency, weather and word meanings."),
            system: false,
            setting: "webEnabled",
            page: "",
            needs: "",
            online: qsTr("Only when you press Enter on a row that says so: your search engine, the European Central Bank for money, open-meteo.com for weather, dictionaryapi.dev for words."),
            pictures: ["palette-sites.png"],
            uses: [[qsTr("?? and your words"), qsTr("A web search")], ["!yt lofi", qsTr("Searches one site. ! alone lists them all")], ["20 usd in eur", qsTr("Money")], ["weather delhi", qsTr("The weather")], ["define serendipity", qsTr("What a word means")], [qsTr("New quick link"), qsTr("An address or folder with a name; {query} takes your words")]],
            tips: [],
            limits: [],
            settings: [
                {
                    title: qsTr("Search the web with"),
                    value: qsTr("Browser's own"),
                    about: qsTr("The search engine for web searches.")
                },
                {
                    title: qsTr("Open links in"),
                    value: qsTr("System default"),
                    about: qsTr("The browser for links and web searches.")
                },
                {
                    title: qsTr("Bookmarks"),
                    value: qsTr("Off"),
                    about: qsTr("Find the bookmarks of Chrome, Chromium, Brave, Edge and Vivaldi.")
                },
                {
                    title: qsTr("Sites to search"),
                    value: qsTr("A built-in list"),
                    about: qsTr("Add your own site, with its letters and its search address.")
                }
            ]
        },
        {
            id: "ai",
            icon: "emoji",
            name: qsTr("AI answers"),
            description: qsTr("Ask your own Claude command line or Ollama."),
            system: false,
            setting: "aiEnabled",
            page: "",
            needs: qsTr("Ollama, or Claude Code with your own account"),
            online: qsTr("Ollama: nowhere, the model runs on your computer. Claude: your text goes to Anthropic, only when you press Enter."),
            pictures: [],
            uses: [[qsTr("ask and your question"), qsTr("One answer")], [qsTr("Selected text, then Ctrl+T"), qsTr("Fix spelling, summarise, explain, translate, shorten, write a reply")]],
            tips: [qsTr("Claude is started without any tools, so it cannot read files or run commands.")],
            limits: [qsTr("One question is one answer; there is no chat yet. Ollama is not tested yet.")],
            settings: [
                {
                    title: qsTr("Answer questions with"),
                    value: qsTr("What is installed"),
                    about: qsTr("Claude or Ollama, or off.")
                }
            ]
        },
        {
            id: "everyday",
            icon: "check",
            name: qsTr("Everyday tools"),
            description: qsTr("Emoji, snippets, timers, reminders, keep awake, focus time, to-do list and notes."),
            system: false,
            setting: "everydayEnabled",
            page: "",
            shortcut: "emoji",
            needs: "",
            online: "",
            pictures: ["palette-emoji.png"],
            uses: [[qsTr("The emoji keys (Ctrl+Alt+E at first)"), qsTr("A small window with emoji by group, at your text cursor. Enter types the emoji in, with the GNOME extension; otherwise it copies")], [qsTr("Emoji and symbols"), qsTr("The same, from the palette")], ["timer 10 min tea", qsTr("A notification in ten minutes")], ["remind me at 17:30 to call", qsTr("A notification at that time")], ["todo buy milk", qsTr("A line in To-do list")], ["note an idea", qsTr("A line in Daylayer notes.md, in Documents")], [qsTr("Focus time"), qsTr("Notifications off for 25, 50 or 90 minutes")], [qsTr("New snippet"), qsTr("Text you use often")], [qsTr("Snippets"), qsTr("The snippets tab of the same window; Enter types one in")], [qsTr("The hand at the top right"), qsTr("A skin tone for every emoji that takes one")]],
            tips: [qsTr("Reminders come back after a restart, while Daylayer runs.")],
            limits: [],
            settings: []
        }
    ]

    function find(id: string): var {
        return all.find(e => e.id === id) || null;
    }
}
