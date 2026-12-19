// SPDX-License-Identifier: GPL-3.0-or-later
// Extensions (ADR 0012): what the palette offers, one switch each. Only the system ones start
// on. `setting` is the Preferences switch; C++ reads it through preferences::extensionOn().
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    readonly property var system: [
        {
            icon: "grid",
            name: qsTr("Apps"),
            description: qsTr("Start, uninstall and open files with installed apps."),
            setting: "appsEnabled"
        },
        {
            icon: "folder",
            name: qsTr("Files"),
            description: qsTr("Find files and folders, recent files and paths such as ~/."),
            setting: "filesEnabled"
        },
        {
            icon: "sliders",
            name: qsTr("System settings"),
            description: qsTr("Open a page of the system settings."),
            setting: "systemSettingsEnabled"
        },
        {
            icon: "power",
            name: qsTr("System commands"),
            description: qsTr("Lock, sleep, sound, dark mode, media, Wi-Fi, Bluetooth and this computer's facts."),
            setting: "systemCommandsEnabled"
        },
        {
            icon: "calculator",
            name: qsTr("Calculator and clock"),
            description: qsTr("Sums, units, number bases, dates and time zones."),
            setting: "calculatorEnabled"
        }
    ]
    // After Screenshot and Screen recording, which have pages of their own.
    readonly property var more: [
        {
            icon: "layers",
            name: qsTr("Docker"),
            description: qsTr("List, start and stop containers."),
            setting: "dockerEnabled"
        },
        {
            icon: "keyboard",
            name: qsTr("Terminal"),
            description: qsTr("Run a command after >, SSH hosts, scripts and installing packages."),
            setting: "terminalEnabled"
        },
        {
            icon: "text",
            name: qsTr("Developer tools"),
            description: qsTr("Ports, programs, services, Git projects, text tools and a colour picker."),
            setting: "developerEnabled"
        },
        {
            icon: "clipboard",
            name: qsTr("Clipboard history"),
            description: qsTr("Find what was copied before."),
            setting: "clipboardEnabled"
        },
        {
            icon: "monitor",
            name: qsTr("Windows"),
            description: qsTr("Switch, move and tile windows. Needs the GNOME companion."),
            setting: "windowsEnabled"
        },
        {
            icon: "link",
            name: qsTr("Web"),
            description: qsTr("Web search, sites, quick links, bookmarks, currency, weather and word meanings. Goes online only when used."),
            setting: "webEnabled"
        },
        {
            icon: "emoji",
            name: qsTr("AI answers"),
            description: qsTr("Ask your own Claude command line or Ollama."),
            setting: "aiEnabled"
        },
        {
            icon: "check",
            name: qsTr("Everyday tools"),
            description: qsTr("Emoji, snippets, timers, reminders, keep awake, focus time, to-do list and notes."),
            setting: "everydayEnabled"
        }
    ]

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("System")
    }
    Repeater {
        model: page.system

        EnableCard {
            required property var modelData

            module: modelData
        }
    }
    SectionHeader {
        text: qsTr("More")
    }
    Repeater {
        model: ["screenshot", "recording"].map(name => SettingsModules.find(name)).concat(page.more)

        EnableCard {
            required property var modelData

            module: modelData
        }
    }
}
