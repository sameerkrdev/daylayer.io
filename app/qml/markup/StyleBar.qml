// SPDX-License-Identifier: GPL-3.0-or-later
// Style controls for one mark or for the next mark a tool makes: colour, width, line style,
// fill, size, bold, blur style and opacity. Only the fields `values` has are shown.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: bar

    property var values: ({})
    property var colors: []
    property var colorNames: []
    property bool actions: false
    property bool picking: false
    property bool canPick: true
    property bool paletteOpen: false
    signal edited(string key, var value)
    signal pickRequested
    signal duplicateRequested
    signal deleteRequested
    signal editTextRequested

    function has(key) {
        return bar.values !== null && bar.values !== undefined && bar.values[key] !== undefined;
    }

    spacing: Tokens.space

    Row {
        spacing: Tokens.space

        IconButton {
            visible: bar.has("color")
            swatch: bar.has("color") ? bar.values.color : ""
            label: qsTr("Colour")
            checked: bar.paletteOpen
            onActivated: bar.paletteOpen = !bar.paletteOpen
        }
        Stepper {
            visible: bar.has("width")
            label: qsTr("Width")
            value: bar.has("width") ? bar.values.width : 0
            from: 1
            to: 60
            onMoved: v => bar.edited("width", v)
        }
        Row {
            visible: bar.has("dash")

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

                    icon: modelData.icon
                    label: modelData.label
                    checked: bar.has("dash") && bar.values.dash === modelData.dash
                    onActivated: bar.edited("dash", modelData.dash)
                }
            }
        }
        IconButton {
            visible: bar.has("fill")
            icon: "fill"
            filledIcon: bar.has("fill") && bar.values.fill
            label: qsTr("Fill")
            checked: bar.has("fill") && bar.values.fill
            onActivated: bar.edited("fill", !bar.values.fill)
        }
        Stepper {
            visible: bar.has("size")
            label: qsTr("Size")
            value: bar.has("size") ? bar.values.size : 0
            from: 4
            to: 200
            stepSize: 2
            onMoved: v => bar.edited("size", v)
        }
        IconButton {
            visible: bar.has("bold")
            icon: "bold"
            label: qsTr("Bold")
            checked: bar.has("bold") && bar.values.bold
            onActivated: bar.edited("bold", !bar.values.bold)
        }
        IconButton {
            visible: bar.has("style")
            icon: "blur"
            text: qsTr("Pixelate")
            label: text
            checked: bar.has("style") && bar.values.style === "pixelate"
            onActivated: bar.edited("style", "pixelate")
        }
        IconButton {
            visible: bar.has("style")
            icon: "redact"
            filledIcon: true
            text: qsTr("Redact")
            label: text
            checked: bar.has("style") && bar.values.style === "redact"
            onActivated: bar.edited("style", "redact")
        }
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

                text: modelData.text
                label: modelData.label
                checked: bar.has("stepStyle") && bar.values.stepStyle === modelData.value
                onActivated: bar.edited("stepStyle", modelData.value)
            }
        }
        Stepper {
            visible: bar.has("opacity")
            label: qsTr("Opacity")
            value: bar.has("opacity") ? bar.values.opacity : 1
            shown: value * 100
            suffix: "%"
            from: 0.1
            to: 1
            stepSize: 0.1
            onMoved: v => bar.edited("opacity", v)
        }
        Divider {
            vertical: true
            visible: bar.actions
        }
        IconButton {
            visible: bar.actions && bar.has("kind") && ["text", "callout", "step"].includes(bar.values.kind)
            icon: "text"
            label: bar.has("kind") && bar.values.kind === "step" ? qsTr("Edit the label (double-click)") : qsTr("Edit the text (double-click)")
            onActivated: bar.editTextRequested()
        }
        IconButton {
            visible: bar.actions
            icon: "duplicate"
            label: qsTr("Duplicate")
            onActivated: bar.duplicateRequested()
        }
        IconButton {
            visible: bar.actions
            icon: "trash"
            label: qsTr("Delete (Del)")
            onActivated: bar.deleteRequested()
        }
    }
    Row {
        visible: bar.paletteOpen && bar.has("color")
        spacing: Tokens.space

        Repeater {
            model: bar.colors.length

            Rectangle {
                id: swatch

                required property int index
                readonly property bool checked: bar.has("color") && bar.values.color.toUpperCase() === bar.colors[index]

                y: 3
                width: 22
                height: 22
                radius: 11
                color: bar.colors[index]
                border.color: checked ? Tokens.focus : Tokens.border
                border.width: checked ? 3 : 1
                Accessible.role: Accessible.RadioButton
                Accessible.name: bar.colorNames[index]
                Accessible.checked: checked
                Accessible.onPressAction: bar.edited("color", bar.colors[index])

                MouseArea {
                    anchors.fill: parent
                    onClicked: bar.edited("color", bar.colors[swatch.index])
                }
            }
        }
        Rectangle {
            y: 2
            width: 80
            height: 24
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
            visible: bar.canPick
            icon: "picker"
            label: qsTr("Pick a colour from the picture")
            checked: bar.picking
            onActivated: bar.pickRequested()
        }
    }
}
