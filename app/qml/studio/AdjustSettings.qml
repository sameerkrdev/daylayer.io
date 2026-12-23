// SPDX-License-Identifier: GPL-3.0-or-later
// Light, colour and detail of the picture in the image editor. `values` are as adjusted() in
// app/picture_edit.h takes them; changed() has the new ones, 0 for none.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: root

    required property var values
    signal changed(var values)

    readonly property var keys: ["brightness", "contrast", "highlights", "shadows", "black", "middle", "white", "saturation", "temperature", "tint", "hue", "sharpen", "blur", "vignette"]
    // Ready mixes of the values below.
    readonly property var looks: [
        {
            name: qsTr("None"),
            values: {}
        },
        {
            name: qsTr("Clear"),
            values: {
                contrast: 0.12,
                shadows: 0.25,
                saturation: 0.12,
                sharpen: 0.25
            }
        },
        {
            name: qsTr("Vivid"),
            values: {
                contrast: 0.15,
                saturation: 0.45
            }
        },
        {
            name: qsTr("Warm"),
            values: {
                temperature: 0.35,
                saturation: 0.1,
                highlights: -0.15
            }
        },
        {
            name: qsTr("Cold"),
            values: {
                temperature: -0.35,
                contrast: 0.1
            }
        },
        {
            name: qsTr("Faded"),
            values: {
                contrast: -0.25,
                saturation: -0.25,
                brightness: 0.08
            }
        },
        {
            name: qsTr("Black and white"),
            values: {
                saturation: -1,
                contrast: 0.1
            }
        },
        {
            name: qsTr("Noir"),
            values: {
                saturation: -1,
                contrast: 0.5,
                vignette: 0.5
            }
        }
    ]

    component Value: Column {
        id: value

        required property string key
        required property string name
        property real from: -100
        property real to: 100
        property real parts: 100

        width: parent?.width ?? 0

        Text {
            text: value.name
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        Slider {
            width: parent.width
            label: value.name
            from: value.from
            to: value.to
            value: Math.round((root.values[value.key] ?? 0) * value.parts)
            onMoved: moved => root.changed({
                    [value.key]: moved / value.parts
                })
        }
    }

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Look")
    }
    Flow {
        width: parent.width
        spacing: Tokens.space

        Repeater {
            model: root.looks

            TextButton {
                required property var modelData

                text: modelData.name
                onClicked: root.changed(Object.assign({}, ...root.keys.map(key => ({
                            [key]: modelData.values[key] ?? 0
                        }))))
            }
        }
    }
    SectionHeader {
        text: qsTr("Light")
    }
    Value {
        key: "brightness"
        name: qsTr("Brightness")
    }
    Value {
        key: "contrast"
        name: qsTr("Contrast")
    }
    Value {
        key: "highlights"
        name: qsTr("Bright parts")
    }
    Value {
        key: "shadows"
        name: qsTr("Dark parts")
    }
    SectionHeader {
        text: qsTr("Levels")
    }
    Value {
        key: "black"
        name: qsTr("Black from")
        from: 0
        to: 90
    }
    Value {
        key: "middle"
        name: qsTr("Middle")
    }
    Value {
        key: "white"
        name: qsTr("White from")
        from: -90
        to: 0
    }
    SectionHeader {
        text: qsTr("Colour")
    }
    Value {
        key: "saturation"
        name: qsTr("Strength")
    }
    Value {
        key: "temperature"
        name: qsTr("Cold to warm")
    }
    Value {
        key: "tint"
        name: qsTr("Green to pink")
    }
    Value {
        key: "hue"
        name: qsTr("Turn the colours")
        from: -180
        to: 180
        parts: 1
    }
    SectionHeader {
        text: qsTr("Detail")
    }
    Value {
        key: "sharpen"
        name: qsTr("Sharpen")
        from: 0
    }
    Value {
        key: "blur"
        name: qsTr("Blur")
        from: 0
    }
    Value {
        key: "vignette"
        name: qsTr("Darker corners")
        from: 0
    }
}
