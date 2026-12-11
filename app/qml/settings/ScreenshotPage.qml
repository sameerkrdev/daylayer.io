// SPDX-License-Identifier: GPL-3.0-or-later
// Screenshot options: enable, shortcut, copy and save, what is in the picture, and the starting
// markup tool.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend

    spacing: Tokens.padMedium

    EnableCard {
        module: SettingsModules.find("screenshot")
    }
    ShortcutCard {
        backend: page.backend
        shortcut: "capture-screenshot"
    }

    SectionHeader {
        text: qsTr("After capture")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "clipboard"
                title: qsTr("Copy to the clipboard")
                description: qsTr("Paste the screenshot straight into another app.")

                Toggle {
                    checked: Preferences.screenshotCopy
                    enabled: Preferences.screenshotSave
                    label: qsTr("Copy to the clipboard")
                    onToggled: value => Preferences.screenshotCopy = value
                }
            }
            Divider {}
            SettingRow {
                icon: "folder"
                title: qsTr("Save to a folder")
                description: qsTr("Saved as PNG. At least one of copy and save stays on.")

                Toggle {
                    checked: Preferences.screenshotSave
                    enabled: Preferences.screenshotCopy
                    label: qsTr("Save to a folder")
                    onToggled: value => Preferences.screenshotSave = value
                }
            }
            FolderRow {
                backend: page.backend
                visible: Preferences.screenshotSave
                key: "screenshotFolder"
                path: Preferences.screenshotFolder
                fallback: qsTr("Pictures/Screenshots (default)")
            }
        }
    }

    SectionHeader {
        text: qsTr("In the picture")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "select"
                title: qsTr("Mouse pointer")
                description: qsTr("Drawn as an arrow where the pointer was.")

                Toggle {
                    checked: Preferences.screenshotCursor
                    label: qsTr("Mouse pointer")
                    onToggled: value => Preferences.screenshotCursor = value
                }
            }
            Divider {}
            SettingRow {
                icon: "horizontal"
                title: qsTr("Daylayer's toolbars")
                description: qsTr("The capture toolbars, where they are over the selected area.")

                Toggle {
                    checked: Preferences.screenshotToolbar
                    label: qsTr("Daylayer's toolbars")
                    onToggled: value => Preferences.screenshotToolbar = value
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Editor")
    }
    Card {
        width: parent.width

        SettingRow {
            icon: "pen"
            title: qsTr("Start with this tool")
            description: qsTr("The markup tool selected when the editor opens.")

            Segmented {
                options: [
                    {
                        value: "",
                        label: qsTr("Select")
                    },
                    {
                        value: "pen",
                        label: qsTr("Pen")
                    },
                    {
                        value: "arrow",
                        label: qsTr("Arrow")
                    },
                    {
                        value: "box",
                        label: qsTr("Rectangle")
                    },
                    {
                        value: "text",
                        label: qsTr("Text")
                    }
                ]
                current: Preferences.screenshotTool
                onChosen: value => Preferences.screenshotTool = value
            }
        }
    }
}
