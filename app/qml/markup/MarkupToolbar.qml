// SPDX-License-Identifier: GPL-3.0-or-later
// Tool buttons, undo, redo and clear for a MarkupCanvas, with the style of the current tool and
// the emoji choice below them. Children given to the toolbar go at the start of its first row,
// such as the screenshot overlay's Capture button.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: toolbar

    required property MarkupCanvas canvas
    default property alias leading: leadingRow.data
    // Shows an "Add an image" button that emits imageRequested().
    property bool canAddImage: false
    signal imageRequested

    spacing: Tokens.space

    Row {
        spacing: Tokens.space

        Row {
            id: leadingRow

            spacing: Tokens.space
        }
        Divider {
            vertical: true
            visible: leadingRow.children.length > 0
        }
        Repeater {
            model: toolbar.canvas.tools

            IconButton {
                required property var modelData

                icon: modelData.icon
                label: modelData.label
                checked: toolbar.canvas.tool === modelData.tool && toolbar.canvas.pickFor === ""
                onActivated: toolbar.canvas.chooseTool(modelData.tool)
            }
        }
        IconButton {
            visible: toolbar.canAddImage
            icon: "image"
            label: qsTr("Add an image")
            onActivated: toolbar.imageRequested()
        }
        Divider {
            vertical: true
        }
        IconButton {
            icon: "undo"
            label: qsTr("Undo (Ctrl+Z)")
            enabled: toolbar.canvas.history.length > 0
            onActivated: toolbar.canvas.undo()
        }
        IconButton {
            icon: "redo"
            label: qsTr("Redo (Ctrl+Shift+Z)")
            enabled: toolbar.canvas.future.length > 0
            onActivated: toolbar.canvas.redo()
        }
        IconButton {
            icon: "trash"
            label: qsTr("Clear all")
            enabled: toolbar.canvas.marks.length > 0
            onActivated: toolbar.canvas.clearMarks()
        }
    }

    // Style of the next mark the current tool makes.
    StyleBar {
        visible: toolbar.canvas.tool !== "" && toolbar.canvas.tool !== "eraser"
        values: toolbar.canvas.toolStyles[toolbar.canvas.tool] || null
        colors: toolbar.canvas.colors
        colorNames: toolbar.canvas.colorNames
        canPick: toolbar.canvas.canPickColor
        picking: toolbar.canvas.pickFor === "tool"
        onEdited: (key, value) => {
            toolbar.canvas.editToolStyle(key, value);
            toolbar.canvas.restoreFocus();
        }
        onPickRequested: toolbar.canvas.pickFor = toolbar.canvas.pickFor === "tool" ? "" : "tool"
    }

    Row {
        visible: toolbar.canvas.tool === "emoji"
        spacing: 2

        Repeater {
            model: toolbar.canvas.emojis

            IconButton {
                required property string modelData

                text: modelData
                label: modelData
                checked: toolbar.canvas.emoji === modelData
                onActivated: toolbar.canvas.emoji = modelData
            }
        }
    }
}
