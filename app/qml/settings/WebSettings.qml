// SPDX-License-Identifier: GPL-3.0-or-later
// The Web feature's settings: browser, search engine, bookmarks and sites to search.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    property bool emptied: false
    readonly property bool proxied: WebPictures.throughProxy()

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Searching")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Search the web with")
                description: qsTr("Nothing is sent until you choose a web search.")

                PickList {
                    title: qsTr("Search the web with")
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
            SettingRow {
                title: qsTr("Open links in")
                description: qsTr("The browser for links and web searches.")

                PickList {
                    title: qsTr("Open links in")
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
        }
    }
    SectionHeader {
        text: qsTr("Sites to search")
    }
    SitesCard {
        width: parent.width
        backend: page.backend
    }
    SectionHeader {
        text: qsTr("Also found in the palette")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Bookmarks")
                description: qsTr("Find the bookmarks of Chrome, Chromium, Brave, Edge and Vivaldi.")

                Toggle {
                    checked: Preferences.paletteBookmarks
                    label: qsTr("Bookmarks")
                    onToggled: value => Preferences.paletteBookmarks = value
                }
            }
            SettingRow {
                title: qsTr("Browser history")
                description: qsTr("Adds the command Browser history, which searches the pages you visited in Chrome, Chromium, Brave, Edge, Vivaldi and Firefox. It reads a copy of the browsers' files each time you open it, and forgets them after. Needs the sqlite3 program.")

                Toggle {
                    checked: Preferences.paletteHistory
                    label: qsTr("Browser history")
                    onToggled: value => Preferences.paletteHistory = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Weather")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Temperature")
                description: qsTr("For the weather.")

                PickList {
                    title: qsTr("Temperature")
                    options: [
                        {
                            value: "auto",
                            label: qsTr("As my language")
                        },
                        {
                            value: "c",
                            label: "°C"
                        },
                        {
                            value: "f",
                            label: "°F"
                        }
                    ]
                    current: Preferences.temperatureUnit
                    onChosen: value => Preferences.temperatureUnit = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Fetched from websites")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Icons of websites")
                description: qsTr("For your quick links and bookmarks. When one is on the screen, Daylayer asks that website for its icon, so the website sees your address (IP) and the time. No other service is asked, and nothing else is sent.")

                Toggle {
                    checked: Preferences.webIcons
                    label: qsTr("Icons of websites")
                    onToggled: value => Preferences.webIcons = value
                }
            }
            LinkPreviewsRow {}
            SettingRow {
                title: qsTr("What was fetched")
                description: page.proxied && (Preferences.webIcons || Preferences.webPreviews) ? qsTr("A proxy is in use, so nothing is fetched: Daylayer could not check where the websites are.") : qsTr("Icons and pictures are kept for 30 days in Daylayer's cache folder. They are not encrypted, also when the clipboard history is.")

                TextButton {
                    text: page.emptied ? qsTr("Emptied") : qsTr("Empty")
                    onClicked: {
                        WebPictures.empty();
                        page.emptied = true;
                    }
                }
            }
        }
    }
}
