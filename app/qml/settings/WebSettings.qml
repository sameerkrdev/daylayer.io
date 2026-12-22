// SPDX-License-Identifier: GPL-3.0-or-later
// The Web feature's settings: browser, search engine, bookmarks and sites to search.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    // Common languages for the defaults; the codes are those of core/answers/translate.cpp.
    readonly property var languages: [
        {
            value: "en",
            label: qsTr("English")
        },
        {
            value: "de",
            label: qsTr("German")
        },
        {
            value: "fr",
            label: qsTr("French")
        },
        {
            value: "es",
            label: qsTr("Spanish")
        },
        {
            value: "it",
            label: qsTr("Italian")
        },
        {
            value: "pt",
            label: qsTr("Portuguese")
        },
        {
            value: "nl",
            label: qsTr("Dutch")
        },
        {
            value: "ru",
            label: qsTr("Russian")
        },
        {
            value: "ja",
            label: qsTr("Japanese")
        },
        {
            value: "zh-CN",
            label: qsTr("Chinese")
        },
        {
            value: "ko",
            label: qsTr("Korean")
        },
        {
            value: "hi",
            label: qsTr("Hindi")
        }
    ]

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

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
            SettingRow {
                icon: "link"
                title: qsTr("Browser history")
                description: qsTr("Adds the command Browser history, which searches the pages you visited in Chrome, Chromium, Brave, Edge, Vivaldi and Firefox. It reads a copy of the browsers' files each time you open it, and forgets them after. Needs the sqlite3 program.")

                Toggle {
                    checked: Preferences.paletteHistory
                    label: qsTr("Browser history")
                    onToggled: value => Preferences.paletteHistory = value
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
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "text"
                title: qsTr("Translate from")
                description: qsTr("For “hello in german” and “translate …”, when no language is named. Words go to MyMemory (mymemory.translated.net) only when you press Enter on Translate.")

                Segmented {
                    wrapWidth: 360
                    options: page.languages
                    current: Preferences.translateFrom
                    onChosen: value => Preferences.translateFrom = value
                }
            }
            Divider {}
            SettingRow {
                icon: "text"
                title: qsTr("Translate into")
                description: qsTr("Other languages work when you name them, such as “translate hola from spanish to greek”.")

                Segmented {
                    wrapWidth: 360
                    options: page.languages
                    current: Preferences.translateTo
                    onChosen: value => Preferences.translateTo = value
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
