// SPDX-License-Identifier: GPL-3.0-or-later
// The Files feature's settings: which names the palette finds.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "folder"
                title: qsTr("Files")
                description: qsTr("Find files and folders by name in your home folder and on mounted drives. Names are read when you search and stay in memory.")

                Toggle {
                    checked: Preferences.paletteFiles
                    label: qsTr("Files")
                    onToggled: value => Preferences.paletteFiles = value
                }
            }
            SettingRow {
                icon: "timer"
                title: qsTr("Recent files")
                description: qsTr("The three files opened last, while nothing is typed. From the desktop's own list.")

                Toggle {
                    checked: Preferences.paletteRecentFiles
                    label: qsTr("Recent files")
                    onToggled: value => Preferences.paletteRecentFiles = value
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
                icon: "layers"
                title: qsTr("Mounted drives")
                description: qsTr("USB drives and other disks. For a folder on the network, add its path under Also search.")

                Toggle {
                    checked: Preferences.filesDrives
                    label: qsTr("Mounted drives")
                    onToggled: value => Preferences.filesDrives = value
                }
            }
            SettingRow {
                visible: Preferences.paletteFiles
                icon: "search"
                title: qsTr("Hidden files")
                description: qsTr("Also find files and folders whose name starts with a dot, such as .config. They come after the others.")

                Toggle {
                    checked: Preferences.filesHidden
                    label: qsTr("Hidden files")
                    onToggled: value => Preferences.filesHidden = value
                }
            }
            SettingRow {
                visible: Preferences.paletteFiles
                icon: "folder"
                title: qsTr("Sort folders by")
                description: qsTr("When you browse a folder by typing ~/ or /. Folders come first.")

                Segmented {
                    wrapWidth: 300
                    options: [
                        {
                            value: "name",
                            label: qsTr("Name")
                        },
                        {
                            value: "modified",
                            label: qsTr("Date changed")
                        },
                        {
                            value: "created",
                            label: qsTr("Date created")
                        }
                    ]
                    current: Preferences.filesSort
                    onChosen: value => Preferences.filesSort = value
                }
            }
            SettingRow {
                visible: Preferences.paletteFiles
                icon: "folder"
                title: qsTr("Also search")
                description: qsTr("More folders, one per line, such as /srv/projects. Folders inside your home folder are searched already.")
            }
            TextArea {
                visible: Preferences.paletteFiles
                width: parent.width
                implicitHeight: 80
                monospace: true
                label: qsTr("Also search")
                text: Preferences.filesAlsoSearch
                onEdited: text => Preferences.filesAlsoSearch = text
            }
            SettingRow {
                visible: Preferences.paletteFiles
                icon: "close"
                title: qsTr("Leave out system and build files")
                description: qsTr("Files you rarely look for: build output and packages such as node_modules, .git and caches, programs' own data, the trash, Windows and macOS system folders on drives, and files such as *.pyc and Thumbs.db.")

                Toggle {
                    checked: Preferences.filesLeaveOutUsual
                    label: qsTr("Leave out system and build files")
                    onToggled: value => Preferences.filesLeaveOutUsual = value
                }
            }
            SettingRow {
                visible: Preferences.paletteFiles
                icon: "close"
                title: qsTr("Also leave out")
                description: qsTr("One per line: a name, left out everywhere, a path such as ~/Videos, or a name ending such as *.log. Ignore files work too, written as .gitignore: ~/.config/daylayer/ignore for everything, and a .daylayerignore or .ignore file in any folder for what is in it. Leave out of the search, on a found file, adds it to ~/.config/daylayer/ignore.")
            }
            TextArea {
                visible: Preferences.paletteFiles
                width: parent.width
                implicitHeight: 120
                monospace: true
                label: qsTr("Also leave out")
                text: Preferences.filesAlsoLeftOut
                onEdited: text => Preferences.filesAlsoLeftOut = text
            }
            SettingRow {
                visible: Preferences.paletteFiles
                icon: "undo"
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
                            Preferences.filesHidden = true;
                            Preferences.filesSort = "name";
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
