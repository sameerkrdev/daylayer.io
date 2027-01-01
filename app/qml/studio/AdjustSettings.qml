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

    component Value: Slider {
        required property string key
        property real parts: 100

        titled: true
        width: parent?.width ?? 0
        from: -100
        value: Math.round((root.values[key] ?? 0) * parts)
        onMoved: moved => root.changed({
                [key]: moved / parts
            })
    }

    spacing: Tokens.padMedium

    Value {
        key: "brightness"
        label: qsTr("Brightness")
    }
    Value {
        key: "contrast"
        label: qsTr("Contrast")
    }
    Value {
        key: "saturation"
        label: qsTr("Colour")
    }
    Value {
        key: "temperature"
        label: qsTr("Warmth")
    }
    Value {
        key: "sharpen"
        label: qsTr("Sharpness")
        from: 0
    }
    SectionHeader {
        text: qsTr("Ready looks")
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
        key: "highlights"
        label: qsTr("Bright parts")
    }
    Value {
        key: "shadows"
        label: qsTr("Dark parts")
    }
    SectionHeader {
        text: qsTr("Levels")
    }
    Value {
        key: "black"
        label: qsTr("Black from")
        from: 0
        to: 90
    }
    Value {
        key: "middle"
        label: qsTr("Middle")
    }
    Value {
        key: "white"
        label: qsTr("White from")
        from: -90
        to: 0
    }
    SectionHeader {
        text: qsTr("Colour")
    }
    Value {
        key: "tint"
        label: qsTr("Green to pink")
    }
    Value {
        key: "hue"
        label: qsTr("Turn the colours")
        from: -180
        to: 180
        parts: 1
    }
    SectionHeader {
        text: qsTr("Detail")
    }
    Value {
        key: "blur"
        label: qsTr("Blur")
        from: 0
    }
    Value {
        key: "vignette"
        label: qsTr("Darker corners")
        from: 0
    }
}
