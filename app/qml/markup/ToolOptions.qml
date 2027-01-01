// SPDX-License-Identifier: GPL-3.0-or-later
// The options of a MarkupCanvas's current tool, or of the mark that is chosen if the canvas has
// `styleOutside`. MarkupToolbar shows them beside its tools, the image editor under the picture.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: options

    required property MarkupCanvas canvas
    property bool vertical: false
    property alias allColors: style.allColors
    readonly property string tool: canvas.tool
    // The mark that is chosen, where the canvas leaves its style to these options.
    readonly property var mark: canvas.styleOutside ? canvas.selectedMark : null
    readonly property bool any: mark !== null || (tool !== "" && tool !== "eraser")

    spacing: vertical ? Tokens.padSmall : Tokens.space

    // Style of the chosen mark, or of the next one the current tool makes.
    StyleBar {
        id: style

        readonly property string pickFor: options.mark ? "mark" : "tool"

        vertical: options.vertical
        values: options.mark ?? options.canvas.toolStyles[options.tool] ?? null
        colors: options.canvas.colors
        colorNames: options.canvas.colorNames
        canPick: options.canvas.canPickColor
        picking: options.canvas.pickFor === pickFor
        onEdited: (key, value) => {
            if (options.mark)
                options.canvas.editStyle(key, value);
            else
                options.canvas.editToolStyle(key, value);
            options.canvas.restoreFocus();
        }
        onPickRequested: options.canvas.pickFor = options.canvas.pickFor === pickFor ? "" : pickFor

        // Whether, and after how long, what the tool draws disappears.
        ToolOption {
            visible: options.canvas.canFade && MarkupTools.canFade(options.tool) && options.tool !== "ink"
            vertical: options.vertical
            label: qsTr("Disappear")
            showLabel: false

            IconButton {
                icon: "timer"
                text: options.vertical ? "" : qsTr("Disappear")
                label: qsTr("Drawings made with this tool disappear")
                checked: MarkupTools.fades(options.tool)
                onActivated: MarkupTools.setFades(options.tool, !checked)
            }
        }
        ToolOption {
            visible: options.canvas.canFade && MarkupTools.fades(options.tool)
            vertical: options.vertical
            label: qsTr("Gone after")

            Stepper {
                compact: options.vertical
                label: qsTr("Gone after")
                value: Preferences.drawingFadeSeconds
                suffix: qsTr(" s")
                from: 1
                to: 60
                onMoved: v => Preferences.drawingFadeSeconds = v
            }
        }
    }
    Strip {
        visible: options.tool === "emoji" && !options.mark
        vertical: options.vertical
        across: 3

        Repeater {
            model: options.canvas.emojis

            IconButton {
                required property string modelData

                width: options.vertical ? Tokens.toolWidthSmall : Tokens.toolWidth
                text: modelData
                label: modelData
                checked: options.canvas.emoji === modelData
                onActivated: options.canvas.emoji = modelData
            }
        }
    }
}
