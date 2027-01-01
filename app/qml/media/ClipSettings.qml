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

    // The file's name, or what it is.
    readonly property string heading: kind === "" ? qsTr("Whole video") : kind === "texts" ? qsTr("Text") : (chosen?.file ?? "").split("/").pop()

    property string tab: "basic"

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

        Slider {
            id: slider

            width: parent.width
            titled: true
            suffix: ""
            onMoved: value => amount.changed(value)
        }
    }
    // One that goes into a value of the project by itself: `key` is its name there, of which
    // `scale` make one.
    component Field: Amount {
        required property string key
        property real parts: 100
        property real none: 0 // When the project does not say.

        value: (root.chosen?.[key] ?? none) * parts
        onChanged: value => root.change({
                [key]: value / parts
            })
    }
    component Mark: Switch {
        required property string key

        on: root.chosen?.[key] ?? false
        onChanged: value => root.change({
                [key]: value
            })
    }
    component Hint: Text {
        width: parent?.width ?? 0
        wrapMode: Text.Wrap
        color: Tokens.muted
        font.pointSize: Tokens.textHint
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

        ScrollThumb {}

        Column {
            id: content

            x: Tokens.padLarge
            y: Tokens.padMedium
            width: parent.width - 2 * x
            spacing: Tokens.padMedium

            SectionHeader {
                width: parent.width
                elide: Text.ElideMiddle
                text: root.heading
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
                    text: qsTr("Frames per second")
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

            Segmented {
                visible: root.kind === "clips" || root.kind === "pictures"
                options: [["basic", qsTr("Basic")], ["colours", qsTr("Colours")], ["motion", qsTr("Motion")]].map(entry => ({
                            value: entry[0],
                            label: entry[1]
                        }))
                current: root.tab
                onChosen: value => root.tab = value
            }
            Loader {
                active: (root.kind === "clips" || root.kind === "pictures") && root.chosen !== null
                visible: active
                width: parent.width
                sourceComponent: ({
                        basic: basicTab,
                        colours: coloursTab,
                        motion: motionTab
                    })[root.tab]
            }
            Component {
                id: basicTab

                Column {
                    spacing: Tokens.padMedium

                    Field {
                        visible: root.kind === "pictures"
                        key: "width"
                        label: qsTr("Width")
                        from: 2
                    }
                    Field {
                        visible: root.kind === "pictures"
                        key: "opacity"
                        none: 1
                        label: qsTr("Opacity")
                    }
                    Field {
                        visible: root.chosen?.sound ?? false
                        key: "volume"
                        none: 1
                        label: qsTr("Loudness")
                        to: 200
                        stepSize: 5
                    }
                    Field {
                        visible: !root.chosen?.image
                        key: "speed"
                        none: 1
                        label: qsTr("Speed")
                        from: 25
                        to: 400
                        stepSize: 5
                    }
                    Field {
                        key: "brightness"
                        label: qsTr("Brightness")
                        from: -50
                        to: 50
                    }
                    Field {
                        key: "saturation"
                        none: 1
                        label: qsTr("Colour")
                        to: 200
                    }
                    Mark {
                        visible: root.chosen?.sound ?? false
                        key: "clear"
                        label: qsTr("Clearer voice, less noise")
                    }
                    Field {
                        key: "fadeIn"
                        label: qsTr("Fade in, tenths of a second")
                        parts: 10
                        to: 50
                        suffix: ""
                    }
                    Field {
                        key: "fadeOut"
                        label: qsTr("Fade out, tenths of a second")
                        parts: 10
                        to: 50
                        suffix: ""
                    }
                    Hint {
                        visible: root.kind === "clips"
                        text: qsTr("When its shape is another one")
                    }
                    Segmented {
                        visible: root.kind === "clips"
                        options: [["bars", qsTr("Bars")], ["blurred", qsTr("Blurred")], ["fill", qsTr("Cut edges")]].map(entry => ({
                                    value: entry[0],
                                    label: entry[1]
                                }))
                        current: root.chosen?.fill ? "fill" : root.chosen?.blurred ? "blurred" : "bars"
                        onChosen: value => root.change({
                                fill: value === "fill",
                                blurred: value === "blurred"
                            })
                    }
                    Row {
                        spacing: 2

                        IconButton {
                            icon: "redo"
                            label: qsTr("Turn to the right")
                            onActivated: root.change({
                                turn: ((root.chosen?.turn ?? 0) + 90) % 360
                            })
                        }
                        IconButton {
                            icon: "mirror"
                            label: qsTr("Mirror")
                            checked: root.chosen?.mirror ?? false
                            onActivated: root.change({
                                mirror: !root.chosen?.mirror
                            })
                        }
                        IconButton {
                            icon: "flip"
                            label: qsTr("Turn upside down")
                            checked: root.chosen?.flip ?? false
                            onActivated: root.change({
                                flip: !root.chosen?.flip
                            })
                        }
                    }
                    Hint {
                        text: qsTr("Cut off")
                    }
                    Field {
                        key: "cropLeft"
                        label: qsTr("Left")
                        to: 90
                    }
                    Field {
                        key: "cropRight"
                        label: qsTr("Right")
                        to: 90
                    }
                    Field {
                        key: "cropTop"
                        label: qsTr("Top")
                        to: 90
                    }
                    Field {
                        key: "cropBottom"
                        label: qsTr("Bottom")
                        to: 90
                    }
                    Field {
                        visible: (root.chosen?.transition ?? "") !== ""
                        key: "transitionLength"
                        label: qsTr("Transition, tenths of a second")
                        parts: 10
                        from: 1
                        to: 30
                        suffix: ""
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
            Component {
                id: coloursTab

                Column {
                    spacing: Tokens.padMedium

                    Hint {
                        text: qsTr("Look")
                    }
                    PickList {
                        width: parent.width
                        title: qsTr("Look")
                        options: [["", qsTr("None")], ["vivid", qsTr("Vivid")], ["cinema", qsTr("Cinema")], ["vintage", qsTr("Vintage")], ["faded", qsTr("Faded")], ["sepia", qsTr("Sepia")], ["grey", qsTr("Black and white")], ["noir", qsTr("Noir")], ["night", qsTr("Night")]].map(entry => ({
                                    value: entry[0],
                                    label: entry[1]
                                }))
                        current: root.chosen?.look ?? ""
                        onChosen: value => root.change({
                                look: value
                            })
                    }
                    TextButton {
                        readonly property string file: root.chosen?.lut ?? ""

                        icon: file === "" ? "folder" : "close"
                        text: file === "" ? qsTr("Colour table (LUT)") : file.split("/").pop()
                        label: file === "" ? qsTr("Choose a .cube colour table") : qsTr("Take the colour table away")
                        onClicked: file === "" ? root.editor.chooseLut(root.kind, root.index) : root.change({
                            lut: ""
                        })
                    }
                    Field {
                        key: "brightness"
                        label: qsTr("Brightness")
                        from: -50
                        to: 50
                    }
                    Field {
                        key: "contrast"
                        none: 1
                        label: qsTr("Contrast")
                        to: 200
                    }
                    Field {
                        key: "saturation"
                        none: 1
                        label: qsTr("Colour")
                        to: 200
                    }
                    Field {
                        key: "temperature"
                        label: qsTr("Cold to warm")
                        from: -100
                    }
                    Field {
                        key: "sharpen"
                        label: qsTr("Sharpen")
                    }
                    Field {
                        key: "blur"
                        label: qsTr("Blur")
                    }
                    Field {
                        key: "vignette"
                        label: qsTr("Darker corners")
                    }
                    Hint {
                        visible: root.kind === "pictures"
                        text: qsTr("See-through colour, for a green screen")
                    }
                    Segmented {
                        visible: root.kind === "pictures"
                        options: [["", qsTr("None")], ["#00d000", qsTr("Green")], ["#0030ff", qsTr("Blue")]].map(entry => ({
                                    value: entry[0],
                                    label: entry[1]
                                }))
                        current: root.chosen?.key ?? ""
                        onChosen: value => root.change({
                                key: value
                            })
                    }
                    Field {
                        visible: root.kind === "pictures" && (root.chosen?.key ?? "") !== ""
                        key: "keyAmount"
                        label: qsTr("How much of it")
                    }
                }
            }
            Component {
                id: motionTab

                Column {
                    spacing: Tokens.padMedium

                    Hint {
                        text: qsTr("The view goes evenly from its start to its end while this is shown.")
                    }
                    Flow {
                        width: parent.width
                        spacing: Tokens.space

                        Repeater {
                            // Zoom and middle at the start, then at the end.
                            model: [[qsTr("Still"), 1, 0.5, 0.5, 1, 0.5, 0.5], [qsTr("Zoom in"), 1, 0.5, 0.5, 1.4, 0.5, 0.5], [qsTr("Zoom out"), 1.4, 0.5, 0.5, 1, 0.5, 0.5], [qsTr("To the right"), 1.3, 0, 0.5, 1.3, 1, 0.5], [qsTr("To the left"), 1.3, 1, 0.5, 1.3, 0, 0.5], [qsTr("Up"), 1.3, 0.5, 1, 1.3, 0.5, 0], [qsTr("Down"), 1.3, 0.5, 0, 1.3, 0.5, 1]]

                            TextButton {
                                required property var modelData

                                text: modelData[0]
                                onClicked: root.change({
                                    zoom: modelData[1],
                                    centerX: modelData[2],
                                    centerY: modelData[3],
                                    zoomEnd: modelData[4],
                                    centerXEnd: modelData[5],
                                    centerYEnd: modelData[6]
                                })
                            }
                        }
                    }
                    SectionHeader {
                        text: qsTr("Start")
                    }
                    Field {
                        key: "zoom"
                        none: 1
                        label: qsTr("Zoom")
                        from: 100
                        to: 400
                    }
                    Field {
                        key: "centerX"
                        label: qsTr("Left to right")
                    }
                    Field {
                        key: "centerY"
                        label: qsTr("Top to bottom")
                    }
                    SectionHeader {
                        text: qsTr("End")
                    }
                    Field {
                        key: "zoomEnd"
                        none: 1
                        label: qsTr("Zoom")
                        from: 100
                        to: 400
                    }
                    Field {
                        key: "centerXEnd"
                        label: qsTr("Left to right")
                    }
                    Field {
                        key: "centerYEnd"
                        label: qsTr("Top to bottom")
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
                    PickList {
                        width: parent.width
                        title: qsTr("Font")
                        options: [
                            {
                                value: "",
                                label: qsTr("Usual font")
                            }
                        ].concat(root.editor.fonts.map(font => ({
                                    value: font,
                                    label: font
                                })))
                        current: root.chosen?.font ?? ""
                        onChosen: value => root.change({
                                font: value
                            })
                    }
                    PickList {
                        width: parent.width
                        title: qsTr("How it comes and goes")
                        options: [["", qsTr("At once")], ["fade", qsTr("Fades")], ["rise", qsTr("Rises")], ["slide", qsTr("Slides")]].map(entry => ({
                                    value: entry[0],
                                    label: entry[1]
                                }))
                        current: root.chosen?.animation ?? ""
                        onChosen: value => root.change({
                                animation: value
                            })
                    }
                    Mark {
                        key: "bold"
                        label: qsTr("Bold")
                    }
                    Mark {
                        key: "outline"
                        label: qsTr("Outline")
                    }
                    Mark {
                        key: "shadow"
                        label: qsTr("Shadow")
                    }
                    Mark {
                        key: "box"
                        label: qsTr("Dark box behind it")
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
                    Mark {
                        key: "duck"
                        label: qsTr("Quieter while the clips speak")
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
