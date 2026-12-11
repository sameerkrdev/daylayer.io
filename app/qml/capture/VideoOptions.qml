// SPDX-License-Identifier: GPL-3.0-or-later
// Frame rate, quality, size and format of recordings, and the countdown before them.
import QtQuick
import Daylayer

Column {
    id: options

    spacing: Tokens.padMedium

    SettingRow {
        icon: "film"
        title: qsTr("Frames a second")

        Segmented {
            options: [15, 24, 30, 60, 120].map(n => ({
                        value: String(n),
                        label: String(n)
                    }))
            current: String(Preferences.recordingFps)
            onChosen: value => Preferences.recordingFps = Number(value)
        }
    }
    Divider {}
    SettingRow {
        icon: "quality"
        title: qsTr("Quality")

        Segmented {
            options: [
                {
                    value: "32",
                    label: qsTr("Small file")
                },
                {
                    value: "28",
                    label: qsTr("Medium")
                },
                {
                    value: "23",
                    label: qsTr("High")
                },
                {
                    value: "18",
                    label: qsTr("Best")
                }
            ]
            current: String(Preferences.recordingQuality)
            onChosen: value => Preferences.recordingQuality = Number(value)
        }
    }
    Divider {}
    SettingRow {
        icon: "frame"
        title: qsTr("Largest size")

        Segmented {
            options: [
                {
                    value: "0",
                    label: qsTr("As it is")
                },
                {
                    value: "1080",
                    label: "1080p"
                },
                {
                    value: "720",
                    label: "720p"
                },
                {
                    value: "480",
                    label: "480p"
                }
            ]
            current: String(Preferences.recordingMaxHeight)
            onChosen: value => Preferences.recordingMaxHeight = Number(value)
        }
    }
    Divider {}
    SettingRow {
        icon: "image"
        title: qsTr("Video format")
        description: qsTr("H.264 plays everywhere. The others make smaller files.")

        Segmented {
            options: [
                {
                    value: "h264",
                    label: "H.264"
                },
                {
                    value: "hevc",
                    label: "H.265"
                },
                {
                    value: "av1",
                    label: "AV1"
                }
            ]
            current: Preferences.recordingCodec
            onChosen: value => Preferences.recordingCodec = value
        }
    }
    Divider {}
    SettingRow {
        icon: "film"
        title: qsTr("Also save a GIF")
        description: RecordingDevices.hasFfmpeg ? qsTr("Best for short recordings. The video is kept too.") : qsTr("This needs FFmpeg. Install the package ffmpeg.")

        Toggle {
            enabled: RecordingDevices.hasFfmpeg
            checked: Preferences.recordingGif && RecordingDevices.hasFfmpeg
            label: qsTr("Also save a GIF")
            onToggled: value => Preferences.recordingGif = value
        }
    }
    Divider {}
    SettingRow {
        icon: "timer"
        title: qsTr("Countdown")

        Segmented {
            options: [
                {
                    value: "0",
                    label: qsTr("Off")
                },
                {
                    value: "3",
                    label: qsTr("3 s")
                },
                {
                    value: "5",
                    label: qsTr("5 s")
                },
                {
                    value: "10",
                    label: qsTr("10 s")
                }
            ]
            current: String(Preferences.recordingCountdown)
            onChosen: value => Preferences.recordingCountdown = Number(value)
        }
    }
}
