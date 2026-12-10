// SPDX-License-Identifier: GPL-3.0-or-later
// Screen recording options: enable, shortcut, output, encoder, quality and toolbar position.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend

    spacing: Tokens.padMedium

    EnableCard {
        module: SettingsModules.find("recording")
    }
    ShortcutCard {
        backend: page.backend
        shortcut: "capture-record"
    }

    SectionHeader {
        text: qsTr("Output")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "folder"
                title: qsTr("Save recordings to")
                description: qsTr("Saved as MP4 (H.264).")
            }
            FolderRow {
                backend: page.backend
                key: "recordingFolder"
                path: Preferences.recordingFolder
                fallback: qsTr("Videos/Screencasts (default)")
            }
            Divider {}
            SettingRow {
                icon: "film"
                title: qsTr("Encoder")
                description: qsTr("Automatic uses the graphics card's encoder (NVIDIA NVENC) when there is one, and the processor otherwise. Processor only uses more CPU.")

                Segmented {
                    options: [
                        {
                            value: "auto",
                            label: qsTr("Automatic")
                        },
                        {
                            value: "software",
                            label: qsTr("Processor only")
                        }
                    ]
                    current: Preferences.recordingEncoder
                    onChosen: value => Preferences.recordingEncoder = value
                }
            }
            Divider {}
            SettingRow {
                icon: "quality"
                title: qsTr("Quality")
                description: qsTr("Lower numbers look better and make larger files. Default 23.")

                Stepper {
                    bordered: true
                    showLabel: false
                    value: Preferences.recordingQuality
                    from: 10
                    to: 40
                    label: qsTr("Quality")
                    onMoved: value => Preferences.recordingQuality = value
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Recording toolbar")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "move"
                title: qsTr("Toolbar position")
                description: qsTr("Where the toolbar appears when recording starts. It moves just outside the recorded area when it would cover it, and you can drag it by its grip.")
            }
            Segmented {
                x: 34
                options: [
                    {
                        value: "topLeft",
                        label: qsTr("Top left")
                    },
                    {
                        value: "top",
                        label: qsTr("Top")
                    },
                    {
                        value: "topRight",
                        label: qsTr("Top right")
                    },
                    {
                        value: "bottomLeft",
                        label: qsTr("Bottom left")
                    },
                    {
                        value: "bottom",
                        label: qsTr("Bottom")
                    },
                    {
                        value: "bottomRight",
                        label: qsTr("Bottom right")
                    }
                ]
                current: Preferences.recordingBarPosition
                onChosen: value => Preferences.recordingBarPosition = value
            }
        }
    }
}
