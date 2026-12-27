// SPDX-License-Identifier: GPL-3.0-or-later
// Tool buttons, clear, undo and redo for a MarkupCanvas, and the options of the current tool:
// under the tools, or beside them when `vertical`. Children given to the toolbar go before the
// tools, such as the screenshot overlay's Capture button or the recording controls.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Grid {
    id: toolbar

    required property MarkupCanvas canvas
    default property alias leading: leadingRow.data
    property bool open: true // False: only the leading children show.
    property bool vertical: false
    property bool mirrored: false // Vertical, with the options on the left: for the right edge.
    // Shows an "Add an image" button that emits imageRequested().
    property bool canAddImage: false
    // Only the usual tools until "More" is pressed. A tool chosen by its key shows too.
    property bool brief: false
    readonly property var usual: ["", "pen", "arrow", "box", "text", "blur"]
    signal imageRequested

    columns: vertical ? 3 : 1
    layoutDirection: vertical && mirrored ? Qt.RightToLeft : Qt.LeftToRight
    spacing: Tokens.padSmall

    Flow {
        id: main

        flow: toolbar.vertical ? Flow.TopToBottom : Flow.LeftToRight
        spacing: Tokens.space

        Row {
            id: leadingRow

            visible: children.length > 0
            spacing: Tokens.space
        }
        Divider {
            visible: leadingRow.visible && toolbar.open
            vertical: !toolbar.vertical
            width: toolbar.vertical ? tools.width : 1
        }
        Strip {
            id: tools

            visible: toolbar.open
            vertical: toolbar.vertical

            Repeater {
                model: toolbar.canvas.tools

                IconButton {
                    required property var modelData

                    visible: !toolbar.brief || checked || toolbar.usual.includes(modelData.tool)
                    icon: modelData.icon
                    label: MarkupTools.labelWithKey(modelData)
                    checked: toolbar.canvas.tool === modelData.tool && toolbar.canvas.pickFor === ""
                    onActivated: toolbar.canvas.chooseTool(modelData.tool)
                }
            }
            IconButton {
                visible: toolbar.canAddImage && !toolbar.brief
                icon: "image"
                label: qsTr("Add an image")
                onActivated: toolbar.imageRequested()
            }
            IconButton {
                visible: !toolbar.brief
                icon: "trash"
                label: qsTr("Clear all")
                enabled: toolbar.canvas.shownMarks.length > 0
                onActivated: toolbar.canvas.clearMarks()
            }
        }
        Divider {
            visible: toolbar.open
            vertical: !toolbar.vertical
            width: toolbar.vertical ? tools.width : 1
        }
        Strip {
            visible: toolbar.open
            vertical: toolbar.vertical

            IconButton {
                icon: "undo"
                label: qsTr("Undo (Ctrl+Z)")
                enabled: toolbar.canvas.history.length > 0 || toolbar.canvas.moreToUndo || toolbar.canvas.fading.length > 0
                onActivated: toolbar.canvas.undo()
            }
            IconButton {
                icon: "redo"
                label: qsTr("Redo (Ctrl+Shift+Z)")
                enabled: toolbar.canvas.future.length > 0 || (toolbar.canvas.moreToRedo && toolbar.canvas.history.length === 0)
                onActivated: toolbar.canvas.redo()
            }
            IconButton {
                visible: toolbar.brief
                icon: "chevron"
                text: toolbar.vertical ? "" : qsTr("More")
                label: qsTr("Show all tools")
                onActivated: toolbar.brief = false
            }
        }
    }

    Divider {
        visible: options.visible
        vertical: toolbar.vertical
        width: toolbar.vertical ? 1 : Math.max(main.width, options.width)
        height: toolbar.vertical ? Math.max(main.height, options.height) : 1
    }

    Column {
        id: options

        readonly property string tool: toolbar.canvas.tool

        visible: toolbar.open && tool !== "" && tool !== "eraser"
        spacing: toolbar.vertical ? Tokens.padSmall : Tokens.space

        // Style of the next mark the current tool makes.
        StyleBar {
            vertical: toolbar.vertical
            values: toolbar.canvas.toolStyles[options.tool] || null
            colors: toolbar.canvas.colors
            colorNames: toolbar.canvas.colorNames
            canPick: toolbar.canvas.canPickColor
            picking: toolbar.canvas.pickFor === "tool"
            onEdited: (key, value) => {
                toolbar.canvas.editToolStyle(key, value);
                toolbar.canvas.restoreFocus();
            }
            onPickRequested: toolbar.canvas.pickFor = toolbar.canvas.pickFor === "tool" ? "" : "tool"

            // Whether, and after how long, what the tool draws disappears.
            ToolOption {
                visible: toolbar.canvas.canFade && MarkupTools.canFade(options.tool) && options.tool !== "ink"
                vertical: toolbar.vertical
                label: qsTr("Disappear")
                showLabel: false

                IconButton {
                    icon: "timer"
                    text: toolbar.vertical ? "" : qsTr("Disappear")
                    label: qsTr("Drawings made with this tool disappear")
                    checked: MarkupTools.fades(options.tool)
                    onActivated: MarkupTools.setFades(options.tool, !checked)
                }
            }
            ToolOption {
                visible: toolbar.canvas.canFade && MarkupTools.fades(options.tool)
                vertical: toolbar.vertical
                label: qsTr("Gone after")

                Stepper {
                    compact: toolbar.vertical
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
            visible: options.tool === "emoji"
            vertical: toolbar.vertical
            across: 3

            Repeater {
                model: toolbar.canvas.emojis

                IconButton {
                    required property string modelData

                    width: toolbar.vertical ? Tokens.toolWidthSmall : Tokens.toolWidth
                    text: modelData
                    label: modelData
                    checked: toolbar.canvas.emoji === modelData
                    onActivated: toolbar.canvas.emoji = modelData
                }
            }
        }
    }
}
