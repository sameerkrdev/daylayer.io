// SPDX-License-Identifier: GPL-3.0-or-later
// The Files feature's settings: which names the palette finds.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    // Asked once: whether GNOME's index of what is in files is there.
    readonly property bool hasIndex: LocalTools.has("localsearch")

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Where to search")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Search the whole computer")
                description: qsTr("Also /etc, /usr and the other system folders. Reading the names takes longer.")

                Toggle {
                    checked: Preferences.filesWholeComputer
                    label: qsTr("Search the whole computer")
                    onToggled: value => Preferences.filesWholeComputer = value
                }
            }
            SettingRow {
                title: qsTr("Mounted drives")
                description: qsTr("USB drives and other disks. For a folder on the network, add it under Also search.")

                Toggle {
                    checked: Preferences.filesDrives
                    label: qsTr("Mounted drives")
                    onToggled: value => Preferences.filesDrives = value
                }
            }
            SettingRow {
                title: qsTr("Also search")
                description: qsTr("More folders, such as one on the network. Folders inside your home folder are searched already.")
            }
            LineList {
                width: parent.width
                backend: page.backend
                label: qsTr("Also search")
                text: Preferences.filesAlsoSearch
                onEdited: text => Preferences.filesAlsoSearch = text
            }
        }
    }
    SectionHeader {
        text: qsTr("What to find")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Search inside files")
                description: page.hasIndex ? qsTr("Search files also lists documents that have your words in them, below those found by name. From GNOME's own index, which reads the folders you chose in GNOME Settings, Search.") : qsTr("Not available: GNOME's index (localsearch) is not installed.")

                Toggle {
                    enabled: page.hasIndex
                    checked: Preferences.filesInside && page.hasIndex
                    label: qsTr("Search inside files")
                    onToggled: value => Preferences.filesInside = value
                }
            }
            SettingRow {
                title: qsTr("Hidden files")
                description: qsTr("Also find files and folders whose name starts with a dot, such as .config. They come after the others.")

                Toggle {
                    checked: Preferences.filesHidden
                    label: qsTr("Hidden files")
                    onToggled: value => Preferences.filesHidden = value
                }
            }
            SettingRow {
                title: qsTr("Leave out system and build files")
                description: qsTr("Files you rarely look for: build output and packages such as node_modules, .git and caches, programs' own data, the trash, Windows and macOS system folders on drives, and files such as *.pyc and Thumbs.db.")

                Toggle {
                    checked: Preferences.filesLeaveOutUsual
                    label: qsTr("Leave out system and build files")
                    onToggled: value => Preferences.filesLeaveOutUsual = value
                }
            }
            SettingRow {
                title: qsTr("Also leave out")
                description: qsTr("A name, left out everywhere, a path such as ~/Videos, or a name ending such as *.log. Ignore files work too, written as .gitignore: ~/.config/daylayer/ignore for everything, and a .daylayerignore or .ignore file in any folder for what is in it. Leave out of the search, on a found file, adds it to ~/.config/daylayer/ignore.")
            }
            LineList {
                width: parent.width
                label: qsTr("Also leave out")
                hint: qsTr("A name, a path or *.log")
                builtIn: Preferences.filesLeaveOutUsual ? page.backend.usuallyLeftOut() : []
                text: Preferences.filesAlsoLeftOut
                onEdited: text => Preferences.filesAlsoLeftOut = text
            }
        }
    }
    SectionHeader {
        text: qsTr("Reset")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Start again")
                description: resetButton.sure ? qsTr("Your folders and the names you left out above go. Press again if you are sure.") : qsTr("Sets everything on this page as it was at first. The ignore files stay.")

                TextButton {
                    id: resetButton

                    property bool sure: false

                    text: sure ? qsTr("Sure?") : qsTr("Reset")
                    onClicked: {
                        if (sure) {
                            Preferences.filesWholeComputer = false;
                            Preferences.filesDrives = true;
                            Preferences.filesHidden = false;
                            Preferences.filesInside = false;
                            Preferences.filesAlsoSearch = "";
                            Preferences.filesLeaveOutUsual = true;
                            Preferences.filesAlsoLeftOut = "";
                        }
                        sure = !sure;
                    }
                }
            }
        }
    }
}
