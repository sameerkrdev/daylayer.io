// SPDX-License-Identifier: GPL-3.0-or-later
// Style controls for one mark or for the next mark a tool makes: colour, width, line style,
// fill, size, bold, blur style and opacity. Only the fields `values` has are shown. Children
// given to the bar, as ToolOptions, follow its own options.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: bar

    default property alias extra: options.data
    property var values: ({})
    property var colors: []
    property var colorNames: []
    property bool actions: false
    property bool picking: false
    property bool canPick: true
    property bool paletteOpen: false
    property bool allColors: false // They are in the bar itself, not behind a button.
    property bool layersOpen: false
    // Whether the mark can go further up or down the stack.
    property bool canRaise: false
    property bool canLower: false
    property bool vertical: false
    signal edited(string key, var value)
    signal pickRequested
    // Move the mark to "front", "back", "forward" or "backward".
    signal restackRequested(string to)
    signal duplicateRequested
    signal deleteRequested
    signal editTextRequested

    function has(key) {
        return bar.values !== null && bar.values !== undefined && bar.values[key] !== undefined;
    }

    spacing: Tokens.space

    Flow {
        id: options

        flow: bar.vertical ? Flow.TopToBottom : Flow.LeftToRight
        spacing: bar.vertical ? Tokens.padSmall : Tokens.padMedium

        ToolOption {
            visible: bar.has("color")
            vertical: bar.vertical
            label: qsTr("Colour")
            showLabel: false

            Item {
                id: colorSlot

                visible: bar.allColors
                width: palette.width
                height: palette.height
            }
            IconButton {
                visible: !bar.allColors
                swatch: bar.has("color") ? bar.values.color : ""
                label: qsTr("Colour")
                checked: bar.paletteOpen
                onActivated: bar.paletteOpen = !bar.paletteOpen
            }
        }
        ToolOption {
            visible: bar.has("width")
            vertical: bar.vertical
            label: qsTr("Width")

            Stepper {
                compact: bar.vertical
                label: qsTr("Width")
                value: bar.has("width") ? bar.values.width : 0
                from: 1
                to: 60
                onMoved: v => bar.edited("width", v)
            }
        }
        ToolOption {
            visible: bar.has("dash")
            vertical: bar.vertical
            label: qsTr("Line")
            showLabel: false

            Repeater {
                model: [
                    {
                        dash: "solid",
                        icon: "solid",
                        label: qsTr("Solid line")
                    },
                    {
                        dash: "dash",
                        icon: "dashed",
                        label: qsTr("Dashed line")
                    },
                    {
                        dash: "dot",
                        icon: "dotted",
                        label: qsTr("Dotted line")
                    }
                ]

                IconButton {
                    required property var modelData

                    width: bar.vertical ? Tokens.toolWidthSmall : Tokens.toolWidth
                    icon: modelData.icon
                    label: modelData.label
                    checked: bar.has("dash") && bar.values.dash === modelData.dash
                    onActivated: bar.edited("dash", modelData.dash)
                }
            }
        }
        ToolOption {
            visible: bar.has("fill")
            vertical: bar.vertical
            label: qsTr("Fill")
            showLabel: false

            IconButton {
                icon: "fill"
                filledIcon: bar.has("fill") && bar.values.fill
                label: qsTr("Fill")
                checked: bar.has("fill") && bar.values.fill
                onActivated: bar.edited("fill", !bar.values.fill)
            }
        }
        ToolOption {
            visible: bar.has("size")
            vertical: bar.vertical
            label: qsTr("Size")

            Stepper {
                compact: bar.vertical
                label: qsTr("Size")
                value: bar.has("size") ? bar.values.size : 0
                from: 4
                to: 200
                stepSize: 2
                onMoved: v => bar.edited("size", v)
            }
        }
        ToolOption {
            visible: bar.has("bold")
            vertical: bar.vertical
            label: qsTr("Bold")
            showLabel: false

            IconButton {
                icon: "bold"
                label: qsTr("Bold")
                checked: bar.has("bold") && bar.values.bold
                onActivated: bar.edited("bold", !bar.values.bold)
            }
        }
        ToolOption {
            visible: bar.has("style")
            vertical: bar.vertical
            label: qsTr("Effect")
            showLabel: false

            IconButton {
                icon: "blur"
                text: qsTr("Pixelate")
                label: text
                checked: bar.has("style") && bar.values.style === "pixelate"
                onActivated: bar.edited("style", "pixelate")
            }
            IconButton {
                icon: "redact"
                filledIcon: true
                text: qsTr("Redact")
                label: text
                checked: bar.has("style") && bar.values.style === "redact"
                onActivated: bar.edited("style", "redact")
            }
        }
        ToolOption {
            visible: bar.has("stepStyle")
            vertical: bar.vertical
            label: qsTr("Marker")
            showLabel: false

            Repeater {
                model: bar.has("stepStyle") ? [
                    {
                        value: "number",
                        text: "1",
                        label: qsTr("Numbers: 1, 2, 3")
                    },
                    {
                        value: "letter",
                        text: "A",
                        label: qsTr("Letters: A, B, C")
                    },
                    {
                        value: "dot",
                        text: "●",
                        label: qsTr("Dots")
                    }
                ] : []

                IconButton {
                    required property var modelData

                    width: bar.vertical ? Tokens.toolWidthSmall : Tokens.toolWidth
                    text: modelData.text
                    label: modelData.label
                    checked: bar.has("stepStyle") && bar.values.stepStyle === modelData.value
                    onActivated: bar.edited("stepStyle", modelData.value)
                }
            }
        }
        ToolOption {
            visible: bar.has("opacity")
            vertical: bar.vertical
            label: qsTr("Opacity")

            Stepper {
                compact: bar.vertical
                label: qsTr("Opacity")
                value: bar.has("opacity") ? bar.values.opacity : 1
                shown: value * 100
                suffix: "%"
                from: 0.1
                to: 1
                stepSize: 0.1
                onMoved: v => bar.edited("opacity", v)
            }
        }
        Row {
            visible: bar.actions
            spacing: Tokens.space

            Divider {
                vertical: true
            }
            IconButton {
                visible: bar.actions && bar.has("kind") && ["text", "callout", "step"].includes(bar.values.kind)
                icon: "text"
                label: bar.has("kind") && bar.values.kind === "step" ? qsTr("Edit the label (double-click)") : qsTr("Edit the text (double-click)")
                onActivated: bar.editTextRequested()
            }
            IconButton {
                visible: bar.actions && (bar.canRaise || bar.canLower)
                icon: "layers"
                label: qsTr("Layer")
                checked: bar.layersOpen
                onActivated: bar.layersOpen = !bar.layersOpen
            }
            IconButton {
                icon: "duplicate"
                label: qsTr("Duplicate")
                onActivated: bar.duplicateRequested()
            }
            IconButton {
                icon: "trash"
                label: qsTr("Delete (Del)")
                onActivated: bar.deleteRequested()
            }
        }
    }
    Row {
        visible: bar.actions && bar.layersOpen && (bar.canRaise || bar.canLower)
        spacing: Tokens.space

        IconButton {
            icon: "toFront"
            text: qsTr("To front")
            label: qsTr("Bring to front (Ctrl+Shift+])")
            enabled: bar.canRaise
            onActivated: bar.restackRequested("front")
        }
        IconButton {
            icon: "forward"
            text: qsTr("Forward")
            label: qsTr("Bring forward (Ctrl+])")
            enabled: bar.canRaise
            onActivated: bar.restackRequested("forward")
        }
        IconButton {
            icon: "backward"
            text: qsTr("Backward")
            label: qsTr("Send backward (Ctrl+[)")
            enabled: bar.canLower
            onActivated: bar.restackRequested("backward")
        }
        IconButton {
            icon: "toBack"
            text: qsTr("To back")
            label: qsTr("Send to back (Ctrl+Shift+[)")
            enabled: bar.canLower
            onActivated: bar.restackRequested("back")
        }
    }
    Flow {
        id: palette

        parent: bar.allColors ? colorSlot : bar
        visible: (bar.allColors || bar.paletteOpen) && bar.has("color")
        flow: bar.vertical ? Flow.TopToBottom : Flow.LeftToRight
        spacing: Tokens.space

        Strip {
            vertical: bar.vertical
            across: 3

            Repeater {
                model: bar.colors.length

                Item {
                    id: swatch

                    required property int index
                    readonly property bool checked: bar.has("color") && bar.values.color.toUpperCase() === bar.colors[index]

                    width: bar.vertical ? Tokens.toolWidthSmall : 22
                    height: Tokens.toolHeight
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: bar.colorNames[index]
                    Accessible.checked: checked
                    Accessible.onPressAction: bar.edited("color", bar.colors[index])

                    Rectangle {
                        anchors.centerIn: parent
                        width: 22
                        height: 22
                        radius: 11
                        color: bar.colors[swatch.index]
                        border.color: swatch.checked ? Tokens.focus : Tokens.border
                        border.width: swatch.checked ? 3 : 1
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: bar.edited("color", bar.colors[swatch.index])
                    }
                }
            }
        }
        Flow {
            flow: bar.vertical ? Flow.TopToBottom : Flow.LeftToRight
            spacing: Tokens.space

            Rectangle {
                visible: bar.paletteOpen || !bar.allColors
                width: bar.vertical ? Tokens.toolColumn : 80
                height: Tokens.toolHeight
                radius: Tokens.radiusControl
                color: Tokens.canvas
                border.color: hexInput.activeFocus ? Tokens.focus : Tokens.border

                TextInput {
                    id: hexInput

                    anchors.fill: parent
                    anchors.leftMargin: 6
                    verticalAlignment: TextInput.AlignVCenter
                    text: bar.has("color") ? bar.values.color.toUpperCase() : ""
                    color: Tokens.text
                    font.pointSize: Tokens.textHint
                    validator: RegularExpressionValidator {
                        regularExpression: /#[0-9A-Fa-f]{6}/
                    }
                    Accessible.role: Accessible.EditableText
                    Accessible.name: qsTr("Colour as hex, for example #E5484D")
                    onAccepted: bar.edited("color", text.toUpperCase())
                }
            }
            IconButton {
                visible: bar.allColors
                text: "#"
                label: qsTr("Type a colour")
                checked: bar.paletteOpen
                onActivated: bar.paletteOpen = !bar.paletteOpen
            }
            IconButton {
                visible: bar.canPick
                icon: "picker"
                label: qsTr("Pick a colour from the picture")
                checked: bar.picking
                onActivated: bar.pickRequested()
            }
        }
    }
}
