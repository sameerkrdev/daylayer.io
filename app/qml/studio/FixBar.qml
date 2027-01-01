// SPDX-License-Identifier: GPL-3.0-or-later
// What is to say about a RetouchLayer's tool, under the picture: the shape to crop to, or what is
// to be removed. "Remove" is one tool for the user and three here: a thing in the picture (the
// layer's "cover"), a colour (its "clear"), or a drawing on it (the canvas's eraser).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Row {
    id: root

    required property RetouchLayer retouch
    required property MarkupCanvas canvas

    function remove(what: string): void {
        canvas.chooseTool(what === "eraser" ? "eraser" : "");
        retouch.tool = what === "eraser" ? "" : what;
        canvas.restoreFocus();
    }

    component Hint: Text {
        height: Tokens.toolHeight
        verticalAlignment: Text.AlignVCenter
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }

    spacing: Tokens.padMedium

    Segmented {
        visible: root.retouch.tool === "crop"
        options: [[0, qsTr("Free")], [1, "1:1"], [16 / 9, "16:9"], [9 / 16, "9:16"], [4 / 3, "4:3"], [3 / 2, "3:2"], [4 / 5, "4:5"]].map(entry => ({
                    value: String(entry[0]),
                    label: entry[1]
                }))
        current: String(root.retouch.ratio)
        onChosen: value => root.retouch.ratio = Number(value)
    }
    Hint {
        visible: root.retouch.tool === "crop"
        text: qsTr("%1 × %2").arg(Math.round(root.retouch.area.width)).arg(Math.round(root.retouch.area.height))
    }
    TextButton {
        visible: root.retouch.tool === "crop"
        primary: true
        icon: "check"
        text: qsTr("Crop")
        label: qsTr("Crop to this (Enter)")
        onClicked: root.retouch.crop()
    }
    Segmented {
        visible: root.retouch.tool !== "crop"
        options: [
            {
                value: "cover",
                label: qsTr("A thing")
            },
            {
                value: "clear",
                label: qsTr("A colour")
            },
            {
                value: "eraser",
                label: qsTr("A drawing")
            }
        ]
        current: root.retouch.tool || "eraser"
        onChosen: value => root.remove(value)
    }
    Hint {
        visible: root.retouch.tool === "cover"
        text: qsTr("Draw a box around it. Works best where it is plain around it.")
    }
    Hint {
        visible: root.retouch.tool === ""
        text: qsTr("Click a drawing, or drag over several.")
    }
    Hint {
        visible: root.retouch.tool === "clear"
        text: qsTr("Click the colour. Like it:")
    }
    Slider {
        visible: root.retouch.tool === "clear"
        width: 150
        height: Tokens.toolHeight
        label: qsTr("How much else like it goes too")
        suffix: " %"
        value: root.retouch.tolerance * 100
        to: 60
        onMoved: moved => root.retouch.tolerance = moved / 100
    }
    Segmented {
        visible: root.retouch.tool === "clear"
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
}
