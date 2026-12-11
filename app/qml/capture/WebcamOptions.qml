// SPDX-License-Identifier: GPL-3.0-or-later
// Which webcam is recorded, and how it lies on the video.
import QtQuick
import Daylayer

Column {
    id: options

    property bool placed: true // It lies on a screen: it has a place, a size and a shape.
    // The video's size in pixels, for the size in pixels. Here: about the screen's.
    property size videoSize: Qt.size(Screen.width * Screen.devicePixelRatio, Screen.height * Screen.devicePixelRatio)

    spacing: Tokens.padMedium

    SettingRow {
        icon: "webcam"
        title: qsTr("Webcam")
        description: RecordingDevices.webcams.length === 0 ? qsTr("No webcam found.") : ""
    }
    Segmented {
        visible: RecordingDevices.webcams.length > 0
        x: 34
        wrapWidth: options.width - x
        options: [
            {
                value: "",
                label: qsTr("Automatic")
            }
        ].concat(RecordingDevices.webcams)
        current: Preferences.webcamDevice
        onChosen: value => Preferences.webcamDevice = value
    }
    SettingRow {
        visible: options.placed
        icon: "ellipse"
        title: qsTr("Webcam shape")

        Segmented {
            options: [
                {
                    value: "rounded",
                    label: qsTr("Rounded")
                },
                {
                    value: "circle",
                    label: qsTr("Circle")
                },
                {
                    value: "rectangle",
                    label: qsTr("Rectangle")
                }
            ]
            current: Preferences.webcamShape
            onChosen: value => {
                Preferences.webcamShape = value;
                if (value === "circle")
                    Preferences.webcamHeight = Preferences.webcamWidth;
            }
        }
    }
    SettingRow {
        visible: options.placed
        icon: "fullscreen"
        title: qsTr("Webcam size")
        description: qsTr("Or drag its corners on the capture screen, or while recording.")
    }
    SizeEditor {
        visible: options.placed
        x: 34
        width: options.width - x
        videoSize: options.videoSize
        partWidth: Preferences.webcamWidth
        partHeight: Preferences.webcamHeight
        locked: Preferences.webcamRatioLocked || Preferences.webcamShape === "circle"
        canUnlock: Preferences.webcamShape !== "circle"
        onSized: (w, h) => {
            Preferences.webcamWidth = w;
            Preferences.webcamHeight = h;
        }
        onLockToggled: Preferences.webcamRatioLocked = !Preferences.webcamRatioLocked
    }
    SettingRow {
        visible: options.placed
        icon: "move"
        title: qsTr("Webcam place")
        description: qsTr("Or drag the webcam on the capture screen.")
    }
    Segmented {
        visible: options.placed
        x: 34
        wrapWidth: options.width - x
        options: [
            {
                value: "0,0",
                label: qsTr("Top left")
            },
            {
                value: "1,0",
                label: qsTr("Top right")
            },
            {
                value: "0,1",
                label: qsTr("Bottom left")
            },
            {
                value: "1,1",
                label: qsTr("Bottom right")
            },
            {
                value: "0.5,0.5",
                label: qsTr("Middle")
            }
        ]
        current: Preferences.webcamX + "," + Preferences.webcamY
        onChosen: value => [Preferences.webcamX, Preferences.webcamY] = value.split(",").map(Number)
    }
}
