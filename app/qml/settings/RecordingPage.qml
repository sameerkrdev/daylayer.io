// SPDX-License-Identifier: GPL-3.0-or-later
// Screen recording options: enable, shortcut, what is recorded, the video, output, the toolbar and
// disappearing drawings.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend

    spacing: Tokens.padMedium
    Component.onCompleted: RecordingDevices.refresh()

    // Something to record or not; `setting` is its key in Preferences.
    component Choice: SettingRow {
        id: choice

        property string setting

        Toggle {
            checked: Preferences[choice.setting]
            label: choice.title
            onToggled: value => Preferences[choice.setting] = value
        }
    }

    EnableCard {
        module: SettingsModules.find("recording")
    }
    ShortcutCard {
        backend: page.backend
        shortcut: "capture-record"
    }

    SectionHeader {
        text: qsTr("What to record")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "monitor"
                title: qsTr("Screen")
                description: qsTr("All of this can also be changed on the capture screen, before each recording.")
            }
            RecordingSources {
                x: 34
                wrapWidth: parent.width - x
            }
            Divider {}
            Choice {
                icon: "webcam"
                title: qsTr("Webcam")
                setting: "recordWebcam"
            }
            Divider {}
            Choice {
                icon: "microphone"
                title: qsTr("Microphone")
                setting: "recordMicrophone"
            }
            Divider {}
            Choice {
                icon: "sound"
                title: qsTr("Computer sound")
                description: qsTr("What the computer plays.")
                setting: "recordSystemAudio"
            }
        }
    }

    SectionHeader {
        text: qsTr("Video")
    }
    Card {
        width: parent.width

        VideoOptions {
            width: parent.width
        }
    }

    SectionHeader {
        text: qsTr("Webcam and microphone")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            WebcamOptions {
                width: parent.width
            }
            Divider {}
            SoundOptions {
                width: parent.width
            }
        }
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
                description: qsTr("Videos are saved as MP4, recordings of sound only as M4A.")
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
                description: qsTr("Automatic uses the graphics card's encoder (NVIDIA) when there is one, and the processor otherwise. Processor only uses more CPU.")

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
        }
    }

    SectionHeader {
        text: qsTr("In the video")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "select"
                title: qsTr("Mouse pointer")

                Toggle {
                    checked: Preferences.recordingCursor
                    label: qsTr("Mouse pointer")
                    onToggled: value => Preferences.recordingCursor = value
                }
            }
            Divider {}
            SettingRow {
                icon: "horizontal"
                title: qsTr("Recording toolbar")
                description: qsTr("When off, the toolbar hides if there is no room for it outside the recorded area, as with the full screen. The shortcut above then pauses and shows it; press it again to stop.")

                Toggle {
                    checked: Preferences.recordingToolbar
                    label: qsTr("Recording toolbar in the video")
                    onToggled: value => Preferences.recordingToolbar = value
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
                icon: "horizontal"
                title: qsTr("Toolbar layout")
                description: qsTr("Also a button on the toolbar itself.")

                Segmented {
                    options: [
                        {
                            value: "horizontal",
                            label: qsTr("Horizontal")
                        },
                        {
                            value: "vertical",
                            label: qsTr("Vertical")
                        }
                    ]
                    current: Preferences.recordingBarVertical ? "vertical" : "horizontal"
                    onChosen: value => Preferences.recordingBarVertical = value === "vertical"
                }
            }
            Divider {}
            SettingRow {
                icon: "move"
                title: qsTr("Toolbar position")
                description: qsTr("Where the toolbar appears when recording starts. It moves just outside the recorded area when it would cover it, and you can drag it by its grip.")
            }
            Segmented {
                x: 34
                wrapWidth: parent.width - x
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
                        value: "left",
                        label: qsTr("Left")
                    },
                    {
                        value: "right",
                        label: qsTr("Right")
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

    SectionHeader {
        text: qsTr("Disappearing drawings")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "timer"
                title: qsTr("Seconds on screen")
                description: qsTr("How long a disappearing drawing stays while recording. Also on the drawing toolbar.")

                Stepper {
                    bordered: true
                    value: Preferences.drawingFadeSeconds
                    from: 1
                    to: 60
                    label: qsTr("Seconds on screen")
                    onMoved: value => Preferences.drawingFadeSeconds = value
                }
            }
            Divider {}
            SettingRow {
                icon: "ink"
                title: qsTr("Tools that disappear")
                description: qsTr("The disappearing pen always does. Choose other tools that should too.")
            }
            Strip {
                x: 34

                Repeater {
                    model: MarkupTools.all.filter(t => t.fades && t.tool !== "ink")

                    IconButton {
                        required property var modelData

                        icon: modelData.icon
                        label: modelData.label
                        bordered: true
                        checked: MarkupTools.fades(modelData.tool)
                        onActivated: MarkupTools.setFades(modelData.tool, !checked)
                    }
                }
            }
        }
    }
}
