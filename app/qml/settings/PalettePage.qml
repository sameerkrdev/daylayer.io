// SPDX-License-Identifier: GPL-3.0-or-later
// Command palette options.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend

    spacing: Tokens.padMedium

    ShortcutCard {
        backend: page.backend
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
                description: qsTr("How tall the palette is.")

                Stepper {
                    bordered: true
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
            Divider {}
            SettingRow {
                icon: "folder"
                title: qsTr("Files")
                description: qsTr("Find files and folders by name, hidden ones too, in your home folder and on mounted drives. Names are read when you search and stay in memory.")

                Toggle {
                    checked: Preferences.paletteFiles
                    label: qsTr("Files")
                    onToggled: value => Preferences.paletteFiles = value
                }
            }
            SettingRow {
                visible: Preferences.paletteFiles
                icon: "monitor"
                title: qsTr("Search the whole computer")
                description: qsTr("Also /etc, /usr and the other system folders. Reading the names takes longer.")

                Toggle {
                    checked: Preferences.filesWholeComputer
                    label: qsTr("Search the whole computer")
                    onToggled: value => Preferences.filesWholeComputer = value
                }
            }
            SettingRow {
                visible: Preferences.paletteFiles
                icon: "close"
                title: qsTr("Folders left out")
                description: qsTr("One per line: a folder's name, left out everywhere, or its path, such as ~/Videos.")
            }
            TextArea {
                visible: Preferences.paletteFiles
                width: parent.width
                implicitHeight: 120
                monospace: true
                label: qsTr("Folders left out")
                text: Preferences.filesLeftOut
                onEdited: text => Preferences.filesLeftOut = text
            }
            Divider {}
            SettingRow {
                icon: "link"
                title: qsTr("Bookmarks")
                description: qsTr("Find the bookmarks of Chrome, Chromium, Brave, Edge and Vivaldi.")

                Toggle {
                    checked: Preferences.paletteBookmarks
                    label: qsTr("Bookmarks")
                    onToggled: value => Preferences.paletteBookmarks = value
                }
            }
            Divider {}
            SettingRow {
                icon: "clipboard"
                title: qsTr("Clipboard history")
                description: qsTr("Remember copied text until Daylayer ends. GNOME lets Daylayer see only what is on the clipboard when a Daylayer window opens, unless its optional extension is on.")

                Toggle {
                    checked: Preferences.paletteClipboard
                    label: qsTr("Clipboard history")
                    onToggled: value => Preferences.paletteClipboard = value
                }
            }
            Divider {}
            SettingRow {
                icon: "link"
                title: qsTr("Open links in")
                description: qsTr("The browser for links and web searches.")

                Segmented {
                    wrapWidth: 360
                    options: [
                        {
                            value: "",
                            label: qsTr("System default")
                        }
                    ].concat(page.backend.browsers)
                    current: Preferences.paletteBrowser
                    onChosen: value => Preferences.paletteBrowser = value
                }
            }
            Divider {}
            SettingRow {
                icon: "search"
                title: qsTr("Search the web with")
                description: qsTr("Nothing is sent until you choose a web search.")

                Segmented {
                    wrapWidth: 360
                    options: [
                        {
                            value: "browser",
                            label: qsTr("Browser's own")
                        },
                        {
                            value: "google",
                            label: qsTr("Google")
                        },
                        {
                            value: "bing",
                            label: qsTr("Bing")
                        },
                        {
                            value: "duckduckgo",
                            label: qsTr("DuckDuckGo")
                        },
                        {
                            value: "brave",
                            label: qsTr("Brave")
                        }
                    ]
                    current: Preferences.paletteSearchWith
                    onChosen: value => Preferences.paletteSearchWith = value
                }
            }
            Divider {}
            SettingRow {
                icon: "emoji"
                title: qsTr("Answer questions with")
                description: qsTr("Claude needs its command line program and your account, and gets the text you send. Ollama works on this computer. Nothing is sent until you choose a row that says so.")

                Segmented {
                    wrapWidth: 360
                    options: [
                        {
                            value: "auto",
                            label: qsTr("What is installed")
                        },
                        {
                            value: "claude",
                            label: "Claude"
                        },
                        {
                            value: "ollama",
                            label: "Ollama"
                        },
                        {
                            value: "off",
                            label: qsTr("Off")
                        }
                    ]
                    current: Preferences.paletteAssistant
                    onChosen: value => Preferences.paletteAssistant = value
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Sites to search")
    }
    SitesCard {
        width: parent.width
        backend: page.backend
    }
}
