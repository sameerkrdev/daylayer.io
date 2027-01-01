// SPDX-License-Identifier: GPL-3.0-or-later
// What the capture screen asks before a recording: which part of the screen, with the webcam or
// sound, and, behind a button, the details.
import QtQuick
import Daylayer

Column {
    id: setup

    property real maxHeight: 600 // Of the whole.
    property bool open: false // The details show.
    property size videoSize: Qt.size(1920, 1080) // In pixels, about.
    property int chosenLayer: -1 // See LayerList.
    signal layerChosen(int index)
    signal pictureWanted

    spacing: Tokens.padSmall

    Row {
        id: bar

        spacing: Tokens.space

        RecordingSources {}
        Divider {
            vertical: true
        }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon: "webcam"
            text: qsTr("Webcam")
            label: qsTr("Record the webcam")
            checked: Preferences.recordWebcam
            onActivated: Preferences.recordWebcam = !Preferences.recordWebcam
        }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon: "microphone"
            text: qsTr("Microphone")
            label: qsTr("Record the microphone")
            checked: Preferences.recordMicrophone
            onActivated: Preferences.recordMicrophone = !Preferences.recordMicrophone
        }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon: "sound"
            text: qsTr("Computer sound")
            label: qsTr("Record what the computer plays")
            checked: Preferences.recordSystemAudio
            onActivated: Preferences.recordSystemAudio = !Preferences.recordSystemAudio
        }
        Divider {
            vertical: true
        }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon: "image"
            text: qsTr("Picture")
            label: qsTr("Put a picture, such as a logo, on the video")
            onActivated: setup.pictureWanted()
        }
        Divider {
            vertical: true
        }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon: "sliders"
            label: qsTr("Recording options")
            checked: setup.open
            onActivated: setup.open = !setup.open
        }
    }
    Text {
        visible: Preferences.recordSource === "workspace"
        x: Tokens.padSmall
        text: qsTr("While you are on another desktop, the video keeps the last picture of this one. Sound and webcam go on.")
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }
    Flickable {
        visible: setup.open
        width: bar.width
        height: Math.min(details.height, Math.max(0, setup.maxHeight - bar.height - setup.spacing))
        contentHeight: details.height
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        clip: true

        Column {
            id: details

            width: parent.width - 2 * Tokens.padSmall
            x: Tokens.padSmall
            topPadding: Tokens.padSmall
            bottomPadding: Tokens.padSmall
            spacing: Tokens.padMedium

            LayerList {
                visible: Preferences.layers().length > 0
                width: parent.width
                videoSize: setup.videoSize
                chosen: setup.chosenLayer
                onChose: index => setup.layerChosen(index)
                onPictureWanted: setup.pictureWanted()
            }
            Divider {
                visible: Preferences.layers().length > 0
            }
            WebcamOptions {
                visible: Preferences.recordWebcam
                width: parent.width
                placed: Preferences.recordSource !== "none"
                videoSize: setup.videoSize
            }
            Divider {
                visible: Preferences.recordWebcam
            }
            SoundOptions {
                visible: Preferences.recordMicrophone
                width: parent.width
            }
            Divider {
                visible: Preferences.recordMicrophone
            }
            VideoOptions {
                width: parent.width
            }
        }
    }
}
