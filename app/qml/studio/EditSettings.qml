// SPDX-License-Identifier: GPL-3.0-or-later
// Changes of the picture itself in the image editor: its shape, its size, and parts of it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: root

    required property RetouchLayer retouch
    required property size pictureSize
    signal edited(string change, var options)
    signal started // The picture wants the keyboard.

    // Turns a tool on, or off again.
    function use(tool: string): void {
        retouch.tool = retouch.tool === tool ? "" : tool;
        started();
    }

    component Hint: Text {
        width: parent?.width ?? 0
        wrapMode: Text.Wrap
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Shape")
    }
    Row {
        spacing: 2

        IconButton {
            icon: "undo"
            label: qsTr("Turn to the left")
            onActivated: root.edited("turn", {
                degrees: 270
            })
        }
        IconButton {
            icon: "redo"
            label: qsTr("Turn to the right")
            onActivated: root.edited("turn", {
                degrees: 90
            })
        }
        IconButton {
            icon: "mirror"
            label: qsTr("Mirror")
            onActivated: root.edited("mirror", {})
        }
        IconButton {
            icon: "flip"
            label: qsTr("Turn upside down")
            onActivated: root.edited("flip", {})
        }
    }
    TextButton {
        icon: "frame"
        primary: root.retouch.tool === "crop"
        text: qsTr("Crop")
        onClicked: root.use("crop")
    }
    Column {
        visible: root.retouch.tool === "crop"
        width: parent.width
        spacing: Tokens.padSmall

        Segmented {
            wrapWidth: parent.width
            options: [[0, qsTr("Free")], [1, "1:1"], [16 / 9, "16:9"], [9 / 16, "9:16"], [4 / 3, "4:3"], [3 / 2, "3:2"], [4 / 5, "4:5"]].map(entry => ({
                        value: String(entry[0]),
                        label: entry[1]
                    }))
            current: String(root.retouch.ratio)
            onChosen: value => root.retouch.ratio = Number(value)
        }
        Hint {
            text: qsTr("%1 × %2 pixels. Enter crops, Esc stops.").arg(Math.round(root.retouch.area.width)).arg(Math.round(root.retouch.area.height))
        }
        TextButton {
            primary: true
            icon: "check"
            text: qsTr("Crop to this")
            onClicked: root.retouch.crop()
        }
    }
    Hint {
        text: qsTr("Straighten, in degrees")
    }
    Row {
        width: parent.width
        spacing: Tokens.padSmall

        Slider {
            id: angle

            width: parent.width - straighten.width - parent.spacing
            label: qsTr("Straighten, in degrees")
            from: -15
            to: 15
            stepSize: 0.5
            onMoved: moved => value = moved
        }
        TextButton {
            id: straighten

            enabled: angle.value !== 0
            text: qsTr("Straighten")
            onClicked: {
                root.edited("straighten", {
                    degrees: angle.value
                });
                angle.value = 0;
            }
        }
    }
    SectionHeader {
        text: qsTr("Size")
    }
    Row {
        spacing: Tokens.space

        TextArea {
            id: wide

            width: 82
            singleLine: true
            label: qsTr("Width")
            text: root.pictureSize.width
            onEdited: text => high.text = Math.max(1, Math.round((Number(text) || 1) * root.pictureSize.height / Math.max(1, root.pictureSize.width)))
        }
        Text {
            height: wide.height
            verticalAlignment: Text.AlignVCenter
            text: "×"
            color: Tokens.muted
        }
        TextArea {
            id: high

            width: 82
            singleLine: true
            label: qsTr("Height")
            text: root.pictureSize.height
        }
        TextButton {
            height: wide.height
            text: qsTr("Resize")
            onClicked: root.edited("resize", {
                width: Number(wide.text) || 0,
                height: Number(high.text) || 0
            })
        }
    }
    Hint {
        text: qsTr("The height follows the width. Change it after that for another shape.")
    }
    SectionHeader {
        text: qsTr("Fix")
    }
    TextButton {
        icon: "eraser"
        primary: root.retouch.tool === "cover"
        text: qsTr("Cover with the surroundings")
        onClicked: root.use("cover")
    }
    Hint {
        visible: root.retouch.tool === "cover"
        text: qsTr("Draw a box around a spot, a word or a small thing. Works best where it is plain around it.")
    }
    TextButton {
        icon: "ink"
        primary: root.retouch.tool === "clear"
        text: qsTr("Remove a background colour")
        onClicked: root.use("clear")
    }
    Column {
        visible: root.retouch.tool === "clear"
        width: parent.width
        spacing: Tokens.padSmall

        Hint {
            text: qsTr("Click the colour. How much else like it goes too:")
        }
        Slider {
            width: parent.width
            label: qsTr("How much else like it goes too")
            suffix: " %"
            value: root.retouch.tolerance * 100
            to: 60
            onMoved: moved => root.retouch.tolerance = moved / 100
        }
        Segmented {
            options: [
                {
                    value: "here",
                    label: qsTr("Where it touches")
                },
                {
                    value: "all",
                    label: qsTr("Everywhere")
                }
            ]
            current: root.retouch.everywhere ? "all" : "here"
            onChosen: value => root.retouch.everywhere = value === "all"
        }
        Hint {
            text: qsTr("Save as PNG or WebP with the frame's background off to keep it see-through.")
        }
    }
    // The boxes are typed into, which ends their bindings.
    onPictureSizeChanged: {
        wide.text = pictureSize.width;
        high.text = pictureSize.height;
    }
}
