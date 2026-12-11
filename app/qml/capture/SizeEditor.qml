// SPDX-License-Identifier: GPL-3.0-or-later
// The width and height of the webcam or a picture on the video, in pixels or in percent of the
// video, with a lock that keeps its shape, as image editors have. Sizes come and go as parts of
// the video's width, both (core::WebcamPlace, core::LayerPlace), so they do not depend on it.
import QtQuick
import Daylayer

Flow {
    id: editor

    property size videoSize: Qt.size(1920, 1080) // In pixels.
    property real partWidth
    property real partHeight
    property bool locked: true
    property bool canUnlock: true
    signal sized(real partWidth, real partHeight)
    signal lockToggled

    readonly property bool percent: Preferences.recordingSizeUnit === "%"
    readonly property real videoWidth: Math.max(1, videoSize.width)
    readonly property real videoHeight: Math.max(1, videoSize.height)

    function setWidth(n) {
        const w = Math.max(0.0001, percent ? n / 100 : n / videoWidth);
        sized(w, locked && partWidth > 0 ? w * partHeight / partWidth : partHeight);
    }
    function setHeight(n) {
        const h = Math.max(0.0001, percent ? n / 100 * videoHeight / videoWidth : n / videoWidth);
        sized(locked && partHeight > 0 ? h * partWidth / partHeight : partWidth, h);
    }

    spacing: Tokens.space

    component Label: Text {
        height: Tokens.toolHeight
        verticalAlignment: Text.AlignVCenter
        color: Tokens.muted
        font.pointSize: Tokens.textHint
        Accessible.ignored: true
    }

    Row {
        spacing: Tokens.space

        Label {
            text: qsTr("W")
        }
        Stepper {
            bordered: true
            editable: true
            boxWidth: 64
            label: qsTr("Width")
            value: Math.round(editor.percent ? editor.partWidth * 100 : editor.partWidth * editor.videoWidth)
            from: 1
            to: editor.percent ? 100 : editor.videoWidth
            stepSize: editor.percent ? 1 : 10
            suffix: editor.percent ? "%" : " px"
            onMoved: value => editor.setWidth(value)
        }
        IconButton {
            icon: "link"
            enabled: editor.canUnlock
            checked: editor.locked
            label: editor.locked ? qsTr("Keeps its shape. Click to change width and height apart") : qsTr("Width and height change apart. Click to keep the shape")
            onActivated: editor.lockToggled()
        }
        Label {
            text: qsTr("H")
        }
        Stepper {
            bordered: true
            editable: true
            boxWidth: 64
            label: qsTr("Height")
            value: Math.round(editor.percent ? editor.partHeight * editor.videoWidth / editor.videoHeight * 100 : editor.partHeight * editor.videoWidth)
            from: 1
            to: editor.percent ? 100 : editor.videoHeight
            stepSize: editor.percent ? 1 : 10
            suffix: editor.percent ? "%" : " px"
            onMoved: value => editor.setHeight(value)
        }
    }
    Segmented {
        options: [
            {
                value: "px",
                label: qsTr("Pixels")
            },
            {
                value: "%",
                label: qsTr("Percent")
            }
        ]
        current: Preferences.recordingSizeUnit
        onChosen: value => Preferences.recordingSizeUnit = value
    }
}
