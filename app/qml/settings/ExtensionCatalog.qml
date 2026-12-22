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
            ids: ["apps", "files", "systemSettings", "systemCommands", "calculator", "web", "ai"]
        },
        {
            name: qsTr("Capture"),
            ids: ["screenshot", "recording"]
        },
        {
            name: qsTr("Everyday"),
            ids: ["clipboard", "everyday", "windows"]
        },
        {
            name: qsTr("Developer"),
            ids: ["docker", "terminal", "developer"]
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
            uses: [["vsc", qsTr("Visual Studio Code: names do not have to be exact"), "vsc"], [qsTr("An app, then Ctrl+K"), qsTr("Open with arguments, quit, force quit, restart, hide, copy its name or path, add to favourites, set an alias or keys, add to a group, uninstall")], [qsTr("An app, then Find leftover files"), qsTr("Its settings and cache folders, to move to the trash")]],
            tips: [qsTr("What you use most comes first."), qsTr("A group starts several apps, files or links at once. Press Ctrl+K on the first one and choose Add to a group.")],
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
            uses: [[qsTr("lock, sleep, restart, dark mode, mute…"), qsTr("Does it; the ones you cannot take back ask first"), "dark mode"], [qsTr("volume 50, camera, airplane, hidden files"), qsTr("Set the volume, turn off the camera or the radios, show hidden files"), "volume"], [qsTr("Eject drives"), qsTr("Eject one removable drive or all"), "Eject drives"], [qsTr("Wi-Fi networks"), qsTr("Join or leave a network"), "Wi-Fi networks"], [qsTr("Bluetooth devices"), qsTr("Connect or disconnect"), "Bluetooth devices"], [qsTr("Sound devices"), qsTr("Choose the speaker and microphone"), "Sound devices"], [qsTr("Now playing"), qsTr("Play, pause and skip"), "Now playing"], [qsTr("About this computer"), qsTr("Memory, disk, battery and address"), "About this computer"]],
            tips: [],
            limits: [qsTr("Listing is tested. Connecting, switching and stopping are not tested yet.")]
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
            tips: [qsTr("Enter copies the answer. Ctrl+K copies it with the question or puts it in the search bar."), qsTr("Calculator history lists your past answers. Pin the ones to keep.")],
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
            uses: [[qsTr("The clipboard keys (Ctrl+Alt+V at first)"), qsTr("A small window with the history, at your text cursor. Enter types a text clip in, with the GNOME extension; otherwise it copies")], [qsTr("Clipboard history"), qsTr("The same, from the palette"), "Clipboard history"], ["Ctrl+P", qsTr("Pins the chosen clip; the star does too")], ["Delete", qsTr("Removes it; the bin does too")], ["Ctrl+K", qsTr("More for the chosen clip: copy, name it, edit then paste, save as a snippet, paste one after another, delete the last minutes, hour or day")], ["Ctrl+Enter", qsTr("Copies in place of typing in, or the other way round when Enter copies (a setting)")], ["Ctrl+1 … Ctrl+9", qsTr("Picks one of the first nine")]],
            tips: [qsTr("Pinned clips stay until you unpin them, past the number of clips and days."), qsTr("Passwords that a password manager copies are left out."), qsTr("Turning the history off forgets everything in it.")],
            limits: [qsTr("Pictures with the GNOME extension were not tested yet.")]
        },
        {
            id: "windows",
            tint: "#A2845E",
            icon: "monitor",
            name: qsTr("Windows"),
            description: qsTr("Switch, move and tile windows."),
            system: false,
            setting: "windowsEnabled",
            needs: qsTr("The GNOME extension"),
            online: "",
            pictures: [],
            uses: [[qsTr("A window's title, or Switch windows"), qsTr("Goes to that window")], ["window", qsTr("Halves, quarters, thirds, fourths, sixths, centre, maximise height or width, edges, exact size, restore, other workspaces and screens"), "window"], [qsTr("Left half, twice"), qsTr("Two thirds, then one third")], [qsTr("Show the desktop"), qsTr("Also: hide other windows, quit all apps, dismiss notifications"), "Show the desktop"]],
            tips: [qsTr("A window command works on the window that you used last. Give the ones you use most a shortcut.")],
            limits: []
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
            online: qsTr("Only when you press Enter on a row that says so: your search engine, the European Central Bank for money, Coinbase for crypto, open-meteo.com for weather, dictionaryapi.dev for words, MyMemory (mymemory.translated.net) for translations, which gets the text."),
            pictures: ["palette-sites.png"],
            uses: [[qsTr("?? and your words"), qsTr("A web search"), "?? "], ["!yt lofi", qsTr("Searches one site. ! alone lists them all"), "!yt lofi"], ["20 usd in eur", qsTr("Money"), "20 usd in eur"], ["weather delhi", qsTr("The weather"), "weather delhi"], ["define serendipity", qsTr("What a word means"), "define serendipity"], ["hello in german", qsTr("A translation. Set the usual languages below"), "hello in german"], ["1 btc in usd", qsTr("Crypto"), "1 btc in usd"], [qsTr("New quick link"), qsTr("An address or folder with a name; {query} takes your words"), "New quick link"]],
            tips: [],
            limits: []
        },
        {
            id: "ai",
            tint: "#BF5AF2",
            icon: "emoji",
            name: qsTr("AI answers"),
            description: qsTr("Ask your own Claude command line or Ollama."),
            system: false,
            setting: "aiEnabled",
            needs: qsTr("Ollama, or Claude Code with your own account"),
            online: qsTr("Ollama: nowhere, the model runs on your computer. Claude: your text goes to Anthropic, only when you press Enter."),
            pictures: [],
            uses: [[qsTr("ask and your question"), qsTr("One answer"), "ask "], [qsTr("Selected text, then Ctrl+T"), qsTr("Fix spelling, summarise, explain, translate, shorten, write a reply")]],
            tips: [qsTr("Claude is started without any tools, so it cannot read files or run commands.")],
            limits: [qsTr("One question is one answer; there is no chat yet. Ollama is not tested yet.")]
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
            uses: [[qsTr("The emoji keys (Ctrl+Alt+E at first)"), qsTr("A small window with emoji by group, at your text cursor. Enter types the emoji in, with the GNOME extension; otherwise it copies")], [qsTr("Emoji and symbols"), qsTr("The same, from the palette"), "Emoji and symbols"], ["timer 10 min tea", qsTr("A notification in ten minutes"), "timer 10 min tea"], ["remind me at 17:30 to call", qsTr("A notification at that time"), "remind me at 17:30 to call"], ["todo buy milk", qsTr("A line in To-do list"), "todo buy milk"], ["note an idea", qsTr("A line in Daylayer notes.md, in Documents"), "note an idea"], [qsTr("Focus time"), qsTr("Notifications off for 25, 50 or 90 minutes"), "Focus time"], [qsTr("New snippet"), qsTr("Text you use often"), "New snippet"], [qsTr("Snippets"), qsTr("The snippets tab of the same window; Enter types one in"), "Snippets"], [qsTr("The hand at the top right"), qsTr("A skin tone for every emoji that takes one")], [qsTr("An emoji, then Ctrl+K"), qsTr("Another skin tone for this one, pin it, your own search words, copy its name or code point")], [qsTr("The clock group"), qsTr("Pinned and most used emoji first")]],
            tips: [qsTr("Reminders come back after a restart, while Daylayer runs.")],
            limits: []
        }
    ]

    function find(id: string): var {
        return all.find(e => e.id === id) || null;
    }
}
