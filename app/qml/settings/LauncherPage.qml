// SPDX-License-Identifier: GPL-3.0-or-later
// Launcher: how the palette searches, what it lists, and what it does with other words.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Return to the start")
                description: qsTr("How long the palette stays on the page and search it was on after it closes.")

                PickList {
                    title: qsTr("Return to the start")
                    options: [
                        {
                            value: "0",
                            label: qsTr("Immediately")
                        },
                        {
                            value: "15",
                            label: qsTr("15 seconds")
                        },
                        {
                            value: "30",
                            label: qsTr("30 seconds")
                        },
                        {
                            value: "60",
                            label: qsTr("60 seconds")
                        },
                        {
                            value: "90",
                            label: qsTr("90 seconds")
                        },
                        {
                            value: "120",
                            label: qsTr("2 minutes")
                        },
                        {
                            value: "180",
                            label: qsTr("3 minutes")
                        }
                    ]
                    current: String(Preferences.paletteKeepSeconds)
                    onChosen: value => Preferences.paletteKeepSeconds = Number(value)
                }
            }

            SettingRow {
                title: qsTr("Search sensitivity")
                description: qsTr("How close to a name your letters have to be. Low finds more, with more that you did not mean.")

                PickList {
                    title: qsTr("Search sensitivity")
                    options: [
                        {
                            value: "loose",
                            label: qsTr("Low")
                        },
                        {
                            value: "normal",
                            label: qsTr("Medium")
                        },
                        {
                            value: "exact",
                            label: qsTr("High")
                        }
                    ]
                    current: Preferences.paletteMatching
                    onChosen: value => Preferences.paletteMatching = value
                }
            }

            SettingRow {
                title: qsTr("Learned words")
                description: qsTr("Which command you choose after a short word, to put it first next time. The counts stay on this computer and are not in backups.")

                TextButton {
                    text: qsTr("Reset")
                    onClicked: {
                        page.backend.palette.forgetLearned();
                        text = qsTr("Done");
                    }
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Customise the search")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Files")
                description: qsTr("File names in the results.")

                Toggle {
                    checked: Preferences.paletteFiles
                    label: qsTr("Files")
                    onToggled: value => Preferences.paletteFiles = value
                }
            }

            SettingRow {
                title: qsTr("Recent files")
                description: qsTr("The files you opened last, while nothing is typed. Others may see them on your screen.")

                Toggle {
                    checked: Preferences.paletteRecentFiles
                    label: qsTr("Recent files")
                    onToggled: value => Preferences.paletteRecentFiles = value
                }
            }

            SettingRow {
                title: qsTr("Bookmarks")
                description: qsTr("Of Chrome, Chromium, Brave, Edge and Vivaldi. Needs Web search and translation.")

                Toggle {
                    checked: Preferences.paletteBookmarks
                    label: qsTr("Bookmarks")
                    onToggled: value => Preferences.paletteBookmarks = value
                }
            }
        }
    }
    FallbackCard {
        width: parent.width
        launcher: page.backend.launcher
    }
    SectionHeader {
        text: qsTr("More")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Results shown before scrolling")

                Stepper {
                    bordered: true
                    value: Preferences.paletteRows
                    from: 4
                    to: 12
                    label: qsTr("Results shown before scrolling")
                    onMoved: value => Preferences.paletteRows = value
                }
            }

            SettingRow {
                title: qsTr("Clear the search when the palette opens")
                description: qsTr("When off, the last search stays and is selected.")

                Toggle {
                    checked: Preferences.paletteClearQuery
                    label: qsTr("Clear the search when the palette opens")
                    onToggled: value => Preferences.paletteClearQuery = value
                }
            }

            SettingRow {
                title: qsTr("Tips")
                description: qsTr("A tip at the foot of the palette while the search is empty. Each one shows once.")

                Toggle {
                    checked: Preferences.paletteTips
                    label: qsTr("Tips")
                    onToggled: value => Preferences.paletteTips = value
                }
            }

            SettingRow {
                title: qsTr("Ask before deleting")
                description: qsTr("Before the palette deletes or moves something to the trash. Quitting programs and emptying the trash always ask.")

                Toggle {
                    checked: Preferences.confirmDeleting
                    label: qsTr("Ask before deleting")
                    onToggled: value => Preferences.confirmDeleting = value
                }
            }
        }
    }
}
