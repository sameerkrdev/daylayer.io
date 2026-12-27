// SPDX-License-Identifier: GPL-3.0-or-later
// Screenshot settings: shortcut, copy and save, what is in the picture, the starting markup tool
// and the drawing tool keys, which recordings and the image editor use too.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend

    spacing: Tokens.padMedium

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
            SettingRow {
                visible: Preferences.screenshotSave
                icon: "image"
                title: qsTr("Show it afterwards")
                description: qsTr("A small card in the corner for a few seconds, to copy, edit or delete the screenshot.")

                Toggle {
                    checked: Preferences.screenshotCard
                    label: qsTr("Show it afterwards")
                    onToggled: value => Preferences.screenshotCard = value
                }
            }
            SettingRow {
                visible: Preferences.screenshotSave
                icon: "trash"
                title: qsTr("Move old screenshots to the trash")
                description: Preferences.screenshotTidyDays > 0 ? qsTr("Only screenshots Daylayer saves from now on, and only while the file is as it was saved. Keep one for good with Ctrl+K, Keep it, in Screenshots and recordings.") : qsTr("Off. When it is on, Daylayer writes down which screenshots it saved, on this computer only, and tidies no other file.")

                Segmented {
                    options: [
                        {
                            value: "0",
                            label: qsTr("Never")
                        },
                        {
                            value: "7",
                            label: qsTr("7 days")
                        },
                        {
                            value: "30",
                            label: qsTr("30 days")
                        },
                        {
                            value: "90",
                            label: qsTr("90 days")
                        }
                    ]
                    current: String(Preferences.screenshotTidyDays)
                    onChosen: value => Preferences.screenshotTidyDays = Number(value)
                }
            }
            SettingRow {
                icon: "folder"
                title: qsTr("Also list pictures and videos from")
                description: qsTr("For Screenshots and recordings in the palette. More folders, one per line, such as ~/Pictures/Phone.")
            }
            TextArea {
                width: parent.width
                implicitHeight: 60
                monospace: true
                label: qsTr("Also list pictures and videos from")
                text: Preferences.capturesAlsoIn
                onEdited: text => Preferences.capturesAlsoIn = text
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

    SectionHeader {
        text: qsTr("Drawing tool keys")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "keyboard"
                title: qsTr("Choose a tool with one key")
                description: qsTr("Works while you draw on a screenshot, in the image editor or on a recording, and never while you type. Click a box and press a letter or number, or Backspace for none. A key another tool has moves to this one.")

                TextButton {
                    enabled: Preferences.toolKeys !== ""
                    text: qsTr("Reset all")
                    onClicked: Preferences.toolKeys = ""
                }
            }
            Grid {
                id: toolKeys

                x: 34
                width: parent.width - x
                columns: 2
                columnSpacing: 2 * Tokens.padLarge
                rowSpacing: Tokens.padSmall

                Repeater {
                    model: MarkupTools.all

                    Item {
                        id: toolKey

                        required property var modelData
                        readonly property string name: modelData.label.split(":")[0]

                        width: (toolKeys.width - toolKeys.columnSpacing) / 2
                        height: 28

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: toolKey.modelData.icon
                            color: Tokens.text
                        }
                        Text {
                            x: 28
                            width: parent.width - x - 100
                            anchors.verticalCenter: parent.verticalCenter
                            text: toolKey.name
                            elide: Text.ElideRight
                            color: Tokens.text
                            font.pointSize: Tokens.textHint
                        }
                        KeyField {
                            anchors.right: parent.right
                            key: MarkupTools.keyOf(toolKey.modelData)
                            label: qsTr("Key for %1").arg(toolKey.name)
                            onCaptured: key => MarkupTools.setKey(toolKey.modelData.tool, key)
                        }
                    }
                }
            }
        }
    }
}
