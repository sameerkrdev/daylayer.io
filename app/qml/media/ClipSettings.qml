// SPDX-License-Identifier: GPL-3.0-or-later
// The settings of what is chosen in the video editor, or of the whole video.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: root

    required property VideoEditorBackend editor
    required property var project
    required property string kind
    required property int index
    required property var chosen // Null for the whole video.
    signal removed
    signal moved(int to)

    readonly property var headings: ({
            clips: chosen?.image ? qsTr("Picture") : qsTr("Clip"),
            texts: qsTr("Text"),
            pictures: chosen?.image ? qsTr("Picture over the video") : qsTr("Video over the video"),
            music: qsTr("Sound")
        })

    function change(values: var): void {
        editor.change(kind, index, values);
    }

    // One value from 0 to 100 %, or in another unit.
    component Amount: Column {
        id: amount

        property alias label: slider.label
        property alias value: slider.value
        property alias from: slider.from
        property alias to: slider.to
        property alias stepSize: slider.stepSize
        property alias suffix: slider.suffix
        signal changed(real value)

        width: parent?.width ?? 0

        Text {
            text: amount.label
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        Slider {
            id: slider

            width: parent.width
            suffix: " %"
            onMoved: value => amount.changed(value)
        }
    }
    component Switch: Item {
        id: row

        property string label
        property bool on
        signal changed(bool value)

        width: parent?.width ?? 0
        height: 24

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: row.label
            color: Tokens.text
            font.pointSize: Tokens.textHint
        }
        Toggle {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            label: row.label
            checked: row.on
            onToggled: value => row.changed(value)
        }
    }
    component Colors: Flow {
        id: colors

        property string current
        signal changed(string value)

        width: parent?.width ?? 0
        spacing: 2

        Repeater {
            model: [["#ffffff", qsTr("White")], ["#000000", qsTr("Black")], ["#ffd60a", qsTr("Yellow")], ["#ff453a", qsTr("Red")], ["#30d158", qsTr("Green")], ["#0a84ff", qsTr("Blue")], ["#ff9f0a", qsTr("Orange")]]

            IconButton {
                required property var modelData

                width: 34
                swatch: modelData[0]
                label: modelData[1]
                checked: colors.current.toLowerCase() === modelData[0]
                onActivated: colors.changed(modelData[0])
            }
        }
    }

    color: Tokens.surface

    Flickable {
        anchors.fill: parent
        contentHeight: content.implicitHeight + 2 * Tokens.padMedium
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: content

            x: Tokens.padMedium
            y: Tokens.padMedium
            width: parent.width - 2 * x
            spacing: Tokens.padMedium

            SectionHeader {
                text: root.headings[root.kind] ?? qsTr("Whole video")
            }

            Column {
                visible: root.kind === ""
                width: parent.width
                spacing: Tokens.padMedium

                Text {
                    text: qsTr("Shape: %1 × %2").arg(root.project.width).arg(root.project.height)
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                Segmented {
                    wrapWidth: parent.width
                    options: ["1920x1080", "1080x1920", "1080x1080", "1080x1350"].map((size, i) => ({
                                value: size,
                                label: ["16:9", "9:16", "1:1", "4:5"][i]
                            }))
                    current: root.project.width + "x" + root.project.height
                    onChosen: value => root.editor.changeProject({
                            width: Number(value.split("x")[0]),
                            height: Number(value.split("x")[1])
                        })
                }
                Text {
                    text: qsTr("Pictures a second")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                Segmented {
                    wrapWidth: parent.width
                    options: ["24", "25", "30", "60"].map(fps => ({
                                value: fps,
                                label: fps
                            }))
                    current: String(root.project.fps)
                    onChosen: value => root.editor.changeProject({
                            fps: Number(value)
                        })
                }
                Text {
                    text: qsTr("Background")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                Colors {
                    current: root.project.background
                    onChanged: value => root.editor.changeProject({
                            background: value
                        })
                }
                Text {
                    width: parent.width
                    text: qsTr("Choose something on the timeline to change its colours, speed, sound and more.")
                    wrapMode: Text.Wrap
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }

            Loader {
                active: (root.kind === "clips" || root.kind === "pictures") && root.chosen !== null
                visible: active
                width: parent.width

                sourceComponent: Column {
                    spacing: Tokens.padMedium

                    Amount {
                        visible: root.kind === "pictures"
                        label: qsTr("Width")
                        from: 2
                        value: (root.chosen?.width ?? 0) * 100
                        onChanged: value => root.change({
                                width: value / 100
                            })
                    }
                    Amount {
                        visible: !root.chosen?.image
                        label: qsTr("Speed")
                        from: 25
                        to: 400
                        stepSize: 5
                        value: (root.chosen?.speed ?? 1) * 100
                        onChanged: value => root.change({
                                speed: value / 100
                            })
                    }
                    Amount {
                        visible: root.chosen?.sound ?? false
                        label: qsTr("Loudness")
                        to: 200
                        stepSize: 5
                        value: (root.chosen?.volume ?? 1) * 100
                        onChanged: value => root.change({
                                volume: value / 100
                            })
                    }
                    Amount {
                        label: qsTr("Brightness")
                        from: -50
                        to: 50
                        value: (root.chosen?.brightness ?? 0) * 100
                        onChanged: value => root.change({
                                brightness: value / 100
                            })
                    }
                    Amount {
                        label: qsTr("Contrast")
                        to: 200
                        value: (root.chosen?.contrast ?? 1) * 100
                        onChanged: value => root.change({
                                contrast: value / 100
                            })
                    }
                    Amount {
                        label: qsTr("Colour")
                        to: 200
                        value: (root.chosen?.saturation ?? 1) * 100
                        onChanged: value => root.change({
                                saturation: value / 100
                            })
                    }
                    Switch {
                        visible: root.kind === "clips"
                        label: qsTr("Fill the picture, cutting the edges")
                        on: root.chosen?.fill ?? false
                        onChanged: value => root.change({
                                fill: value
                            })
                    }
                    Amount {
                        visible: (root.chosen?.transition ?? "") !== ""
                        label: qsTr("Transition, tenths of a second")
                        from: 1
                        to: 30
                        suffix: ""
                        value: (root.chosen?.transitionLength ?? 0.5) * 10
                        onChanged: value => root.change({
                                transitionLength: value / 10
                            })
                    }
                    Row {
                        visible: root.kind === "clips"
                        spacing: Tokens.space

                        TextButton {
                            enabled: root.index > 0
                            icon: "back"
                            text: qsTr("Earlier")
                            onClicked: root.moved(root.index - 1)
                        }
                        TextButton {
                            enabled: root.index < root.project.clips.length - 1
                            icon: "chevron"
                            text: qsTr("Later")
                            onClicked: root.moved(root.index + 1)
                        }
                    }
                }
            }
            Loader {
                active: root.kind === "texts" && root.chosen !== null
                visible: active
                width: parent.width

                sourceComponent: Column {
                    id: textSettings

                    // The box is filled anew for another text, not while the user types in it.
                    readonly property int which: root.index

                    spacing: Tokens.padMedium
                    onWhichChanged: words.text = root.chosen?.text ?? ""

                    TextArea {
                        id: words

                        width: parent.width
                        height: 90
                        wraps: true
                        label: qsTr("Text")
                        onEdited: text => root.change({
                                text: text
                            })
                        Component.onCompleted: text = root.chosen?.text ?? ""
                    }
                    Amount {
                        label: qsTr("Size")
                        from: 2
                        to: 30
                        value: (root.chosen?.size ?? 0) * 100
                        onChanged: value => root.change({
                                size: value / 100
                            })
                    }
                    Colors {
                        current: root.chosen?.color ?? ""
                        onChanged: value => root.change({
                                color: value
                            })
                    }
                    Switch {
                        label: qsTr("Dark box behind it")
                        on: root.chosen?.box ?? false
                        onChanged: value => root.change({
                                box: value
                            })
                    }
                }
            }
            Loader {
                active: root.kind === "music" && root.chosen !== null
                visible: active
                width: parent.width

                sourceComponent: Column {
                    spacing: Tokens.padMedium

                    Amount {
                        label: qsTr("Loudness")
                        to: 200
                        stepSize: 5
                        value: (root.chosen?.volume ?? 0) * 100
                        onChanged: value => root.change({
                                volume: value / 100
                            })
                    }
                    Amount {
                        label: qsTr("Fade in and out, tenths of a second")
                        to: 100
                        suffix: ""
                        value: (root.chosen?.fade ?? 0) * 10
                        onChanged: value => root.change({
                                fade: value / 10
                            })
                    }
                }
            }
            Row {
                visible: root.kind !== ""
                spacing: Tokens.space

                TextButton {
                    icon: "duplicate"
                    text: qsTr("Duplicate")
                    onClicked: root.editor.duplicate(root.kind, root.index)
                }
                TextButton {
                    icon: "trash"
                    text: qsTr("Remove")
                    onClicked: root.removed()
                }
            }
        }
    }
}
