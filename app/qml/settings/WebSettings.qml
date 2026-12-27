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
                title: qsTr("Translate with")
                description: Preferences.translateWith === "offline" ? qsTr("Argos Translate on this computer. No text goes to a website, also when a language is missing.") : qsTr("MyMemory, a free website. It needs no installation, and gets the text and the two languages.")

                Segmented {
                    options: [
                        {
                            value: "mymemory",
                            label: qsTr("MyMemory")
                        },
                        {
                            value: "offline",
                            label: qsTr("This computer")
                        }
                    ]
                    current: Preferences.translateWith
                    onChosen: value => Preferences.translateWith = value
                }
            }
            MissingProgram {
                visible: missing && Preferences.translateWith === "offline"
                width: parent.width
                program: "argos-translate"
                purpose: qsTr("It translates on this computer. The window Translate then says how to get a language.")
            }
            SettingRow {
                visible: Preferences.translateWith !== "offline"
                icon: "keyboard"
                title: qsTr("Translate while I type")
                description: qsTr("In the window Translate, whenever you pause. Everything you type there then goes to MyMemory (mymemory.translated.net), also what you did not finish.")

                Toggle {
                    checked: Preferences.translateLive
                    label: qsTr("Translate while I type")
                    onToggled: value => Preferences.translateLive = value
                }
            }
            Divider {}
            SettingRow {
                icon: "text"
                title: qsTr("Translate from")
                description: qsTr("For “hello in german” and “translate …”, when no language is named. Nothing is translated before you press Enter on Translate.")

                PickList {
                    title: qsTr("Translate from")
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

                PickList {
                    title: qsTr("Translate into")
                    options: page.languages
                    current: Preferences.translateTo
                    onChosen: value => Preferences.translateTo = value
                }
            }
        }
    }
    Card {
        width: parent.width

        SettingRow {
            icon: "weather"
            title: qsTr("Temperature")
            description: qsTr("For the weather.")

            Segmented {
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
    SectionHeader {
        text: qsTr("From the websites themselves")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "image"
                title: qsTr("Icons of websites")
                description: qsTr("For your quick links and bookmarks. When one is on the screen, Daylayer asks that website for its icon, so the website sees your address (IP) and the time. No other service is asked, and nothing else is sent.")

                Toggle {
                    checked: Preferences.webIcons
                    label: qsTr("Icons of websites")
                    onToggled: value => Preferences.webIcons = value
                }
            }
            SettingRow {
                icon: "image"
                title: qsTr("Title and picture of links")
                description: qsTr("For the marked link in the clipboard history, also the first one when it opens, and in the palette's preview. Daylayer then opens that page on its own, so the website sees your address (IP), the link and the time. Links that look private, such as those with a token or to reset a password, are left alone, but that is a guess.")

                Toggle {
                    checked: Preferences.webPreviews
                    label: qsTr("Title and picture of links")
                    onToggled: value => Preferences.webPreviews = value
                }
            }
            SettingRow {
                icon: "trash"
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
    SectionHeader {
        text: qsTr("Sites to search")
    }
    SitesCard {
        width: parent.width
        backend: page.backend
    }
}
