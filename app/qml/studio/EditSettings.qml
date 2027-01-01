// SPDX-License-Identifier: GPL-3.0-or-later
// The shape and the size of the picture in the image editor, and the kind of file it is saved as.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: root

    required property size pictureSize
    required property var formats // As StudioBackend.formats.
    signal edited(string change, var options)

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
        text: qsTr("Saved as")
    }
    Segmented {
        options: root.formats.map(format => ({
                    value: format,
                    label: format === "jpg" ? "JPEG" : format.toUpperCase()
                }))
        current: Preferences.studioFormat
        onChosen: value => Preferences.studioFormat = value
    }
    Hint {
        text: qsTr("PNG and WebP keep what is see-through, if the frame's background is off.")
    }
    // The boxes are typed into, which ends their bindings.
    onPictureSizeChanged: {
        wide.text = pictureSize.width;
        high.text = pictureSize.height;
    }
}
