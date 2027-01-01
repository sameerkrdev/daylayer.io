// SPDX-License-Identifier: GPL-3.0-or-later
// The file tools with a file open: the tools that fit it, the file itself, and the options.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: root

    required property MediaBackend backend
    required property ToolCatalog catalog
    readonly property var file: backend.files[backend.current] ?? ({})
    readonly property var tool: catalog.all[backend.tool] ?? catalog.all["compress"]
    readonly property bool plays: (file.seconds ?? 0) > 0
    // Only these work on one place of a file, or need all of them.
    readonly property bool one: ["trim", "thumbnail"].includes(backend.tool)
    readonly property bool joins: ["merge", "image-pdf", "pdf-merge"].includes(backend.tool)
    readonly property int suiting: backend.files.filter(other => other.kind === file.kind).length
    property bool all: true
    property var values: ({}) // What the user chose, by tool and option.
    property string message: ""

    function keyOf(key: string): string {
        // A place in a file is of that file alone.
        return backend.tool + "/" + key + (one ? "/" + file.path : "");
    }
    function value(key: string): var {
        return values[keyOf(key)] ?? tool.options.find(option => option.key === key)?.start;
    }
    function setValue(key: string, value: var): void {
        values = Object.assign({}, values, {
            [keyOf(key)]: value
        });
    }
    function start(): void {
        const options = {};
        for (const option of tool.options)
            options[option.key] = value(option.key);
        message = backend.start(options, all && !one);
    }
    // "1:02.5", as the options take it.
    function clock(seconds: real): string {
        const tenths = Math.round(seconds * 10);
        const rest = tenths % 600;
        return Math.floor(tenths / 600) + ":" + String(Math.floor(rest / 10)).padStart(2, "0") + (rest % 10 ? "." + rest % 10 : "");
    }
    function secondsOf(text: string, otherwise: real): real {
        const parts = text.trim().split(":").map(Number);
        return text.trim() === "" || parts.some(isNaN) ? otherwise : parts.reduce((sum, part) => sum * 60 + part, 0);
    }

    Connections {
        function onToolChanged() {
            root.message = "";
        }

        target: root.backend
    }
    Shortcut {
        sequence: "Space"
        enabled: root.plays
        onActivated: root.backend.preview.toggle()
    }

    // The tools.
    Rectangle {
        id: side

        width: 208
        height: parent.height
        color: Tokens.side

        Flickable {
            anchors.fill: parent
            contentHeight: tools.implicitHeight + 2 * Tokens.padMedium
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            Column {
                id: tools

                x: Tokens.padSmall
                y: Tokens.padMedium
                width: parent.width - 2 * x
                spacing: 2
                Accessible.role: Accessible.PageTabList
                Accessible.name: qsTr("Tools")

                TextButton {
                    quiet: true
                    icon: "back"
                    text: qsTr("All tools")
                    onClicked: root.backend.startOver()
                }
                SectionHeader {
                    x: 6
                    topPadding: Tokens.padSmall
                    bottomPadding: Tokens.space
                    text: ({
                            video: qsTr("For this video"),
                            sound: qsTr("For this sound"),
                            image: qsTr("For this picture"),
                            pdf: qsTr("For this PDF")
                        })[root.file.kind] ?? qsTr("Tools")
                }
                Repeater {
                    model: root.catalog.groups.reduce((ids, group) => ids.concat(group.ids), []).filter(id => root.backend.fitting.includes(id))

                    NavItem {
                        required property string modelData

                        icon: root.catalog.all[modelData].icon
                        tint: root.catalog.all[modelData].tint
                        label: root.catalog.all[modelData].name
                        current: root.backend.tool === modelData
                        onSelected: root.backend.tool = modelData
                    }
                }
            }
        }
        Rectangle {
            anchors.right: parent.right
            width: 1
            height: parent.height
            color: Tokens.border
        }
    }

    // The file.
    Item {
        id: middle

        x: side.width
        width: parent.width - x - options.width
        height: parent.height

        Text {
            id: name

            x: 20
            y: 20
            width: Math.min(implicitWidth, use.x - x - 120)
            text: root.file.name ?? ""
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
            color: Tokens.text
            font.pointSize: Tokens.textBody + 1
            font.weight: Font.DemiBold
        }
        Text {
            anchors.left: name.right
            anchors.leftMargin: Tokens.padMedium
            anchors.right: use.left
            anchors.rightMargin: Tokens.padSmall
            anchors.baseline: name.baseline
            text: root.file.details ?? ""
            elide: Text.ElideRight
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
        UseInButton {
            id: use

            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.verticalCenter: name.verticalCenter
            path: root.file.path ?? ""
            kind: root.file.kind ?? ""
            without: "file-tools"
        }
        Rectangle {
            id: stage

            x: 20
            y: name.y + name.height + Tokens.padLarge
            width: parent.width - 2 * x
            height: (root.plays ? track.y : strip.y) - y - Tokens.padMedium
            radius: Tokens.radiusCard
            color: root.file.kind === "video" ? "#111111" : Tokens.fill
            clip: true

            VideoView {
                id: view

                // Of the file, as the picture is smaller.
                readonly property real shape: root.file.kind === "video" && root.file.height > 0 ? root.file.width / root.file.height : root.backend.preview.shape

                visible: root.file.kind !== "sound"
                anchors.centerIn: parent
                width: Math.min(parent.width, parent.height * shape)
                height: width / shape
                picture: root.backend.preview.picture
                Accessible.role: Accessible.Graphic
                Accessible.name: qsTr("Preview of %1").arg(root.file.name ?? "")
            }
            Icon {
                visible: root.file.kind === "sound"
                anchors.centerIn: parent
                anchors.verticalCenterOffset: -70
                width: 72
                height: 72
                name: "sound"
                color: Tokens.muted
            }
            // What the crop keeps.
            Rectangle {
                id: crop

                readonly property var sides: String(root.value("shape") ?? "1:1").split(":").map(Number)
                readonly property real shape: sides[0] / sides[1]
                readonly property real place: ({
                        start: 0,
                        end: 1
                    })[root.value("part")] ?? 0.5

                visible: root.backend.tool === "crop" && view.width > 0
                width: Math.min(view.width, view.height * shape)
                height: Math.min(view.height, view.width / shape)
                x: view.x + (view.width - width) * place
                y: view.y + (view.height - height) * place
                color: "transparent"
                border.color: "#FFFFFF"
                border.width: 2

                Repeater {
                    // What is cut off, darkened.
                    model: [[view.x - crop.x, view.y - crop.y, crop.x - view.x, view.height], [crop.width, view.y - crop.y, view.x + view.width - crop.x - crop.width, view.height], [0, view.y - crop.y, crop.width, crop.y - view.y], [0, crop.height, crop.width, view.y + view.height - crop.y - crop.height]]

                    Rectangle {
                        required property var modelData

                        x: modelData[0]
                        y: modelData[1]
                        width: modelData[2]
                        height: modelData[3]
                        color: "#99000000"
                    }
                }
            }
            MouseArea {
                enabled: root.plays
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: root.backend.preview.toggle()

                Rectangle {
                    id: play

                    visible: root.plays && (!root.backend.preview.playing || parent.containsMouse)
                    anchors.centerIn: parent
                    width: 60
                    height: 60
                    radius: 30
                    color: "#CC1D1D1F"
                    border.color: activeFocus ? Tokens.focus : "transparent"
                    border.width: Tokens.focusWidth
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Button
                    Accessible.name: root.backend.preview.playing ? qsTr("Pause (Space)") : qsTr("Play (Space)")
                    Accessible.onPressAction: root.backend.preview.toggle()

                    Icon {
                        anchors.centerIn: parent
                        width: 26
                        height: 26
                        name: root.backend.preview.playing ? "pause" : "play"
                        color: "#FFFFFF"
                    }
                }
            }
        }

        // Where it is, and for some tools what part.
        Item {
            id: track

            readonly property real whole: root.file.seconds ?? 0
            readonly property bool cuts: root.backend.tool === "trim"
            readonly property real from: root.secondsOf(String(root.value("start") ?? ""), 0)
            readonly property real to: Math.min(whole, root.secondsOf(String(root.value("end") ?? ""), whole))

            function xOf(seconds: real): real {
                return film.x + film.width * (whole > 0 ? Math.max(0, Math.min(1, seconds / whole)) : 0);
            }
            function seek(x: real): void {
                const seconds = Math.max(0, Math.min(whole, (x - film.x) / film.width * whole));
                root.backend.preview.seek(seconds);
                if (root.backend.tool === "thumbnail")
                    root.setValue("at", root.clock(seconds));
            }

            visible: root.plays
            x: 20
            y: strip.y - height - Tokens.padMedium
            width: parent.width - 2 * x
            height: 48

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: root.clock(Math.floor(root.backend.preview.position))
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
            Text {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: root.clock(Math.floor(track.whole))
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
            Rectangle {
                id: film

                x: 54
                width: parent.width - 2 * x
                height: parent.height
                radius: Tokens.radiusControl
                color: Tokens.fill
                clip: true

                ClipStrip {
                    anchors.fill: parent
                    previews: root.backend.previews
                    file: root.file.path ?? ""
                    perPixel: track.whole / Math.max(1, width)
                    wave: root.file.kind === "sound" ? 1 : 0
                    waveColor: Tokens.focus
                }
            }
            MouseArea {
                x: film.x
                width: film.width
                height: parent.height
                Accessible.role: Accessible.Slider
                Accessible.name: qsTr("Place in the file")
                onPressed: mouse => track.seek(x + mouse.x)
                onPositionChanged: mouse => track.seek(x + mouse.x)
            }
            Repeater {
                model: track.cuts ? [[film.x, track.xOf(track.from)], [track.xOf(track.to), film.x + film.width]] : []

                Rectangle {
                    required property var modelData

                    x: modelData[0]
                    width: Math.max(0, modelData[1] - x)
                    height: track.height
                    color: Qt.alpha(Tokens.canvas, 0.75)
                }
            }
            Rectangle {
                x: track.xOf(root.backend.preview.position) - 1
                y: -4
                width: 3
                height: parent.height + 8
                radius: 1.5
                color: Tokens.text
            }
            Repeater {
                model: track.cuts ? ["start", "end"] : []

                Rectangle {
                    id: handle

                    required property string modelData
                    readonly property bool first: modelData === "start"

                    function put(seconds: real): void {
                        const least = 0.1;
                        const at = first ? Math.max(0, Math.min(track.to - least, seconds)) : Math.min(track.whole, Math.max(track.from + least, seconds));
                        root.setValue(modelData, root.clock(at));
                        root.backend.preview.seek(at);
                    }

                    x: track.xOf(first ? track.from : track.to) - (first ? width : 0)
                    y: -2
                    width: 14
                    height: parent.height + 4
                    radius: 5
                    color: Tokens.accentFill
                    border.color: activeFocus ? Tokens.text : "transparent"
                    border.width: Tokens.focusWidth
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Slider
                    Accessible.name: first ? qsTr("Start of the part") : qsTr("End of the part")
                    Keys.onLeftPressed: put((first ? track.from : track.to) - 0.1)
                    Keys.onRightPressed: put((first ? track.from : track.to) + 0.1)

                    Rectangle {
                        anchors.centerIn: parent
                        width: 2
                        height: 16
                        radius: 1
                        color: Tokens.onAccent
                    }
                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -4
                        cursorShape: Qt.SizeHorCursor
                        preventStealing: true
                        onPositionChanged: mouse => handle.put((mapToItem(track, mouse.x, 0).x - film.x) / film.width * track.whole)
                    }
                }
            }
        }

        // All files.
        ListView {
            id: strip

            x: 20
            y: parent.height - height - Tokens.padMedium
            width: parent.width - 2 * x
            height: 86
            orientation: ListView.Horizontal
            spacing: Tokens.padMedium
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: root.backend.files
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Files")

            delegate: Item {
                id: entry

                required property var modelData
                required property int index
                readonly property bool shown: root.backend.current === index

                width: 118
                height: ListView.view.height
                activeFocusOnTab: true
                Accessible.role: Accessible.ListItem
                Accessible.name: modelData.name
                Accessible.selected: shown
                Accessible.onPressAction: root.backend.current = index
                Keys.onSpacePressed: root.backend.current = index
                Keys.onReturnPressed: root.backend.current = index
                Keys.onDeletePressed: root.backend.removeFile(index)

                VideoCard {
                    x: 3
                    y: 3
                    width: parent.width - 6
                    height: 58
                    icon: entry.modelData.kind === "sound" ? "sound" : entry.modelData.kind === "pdf" ? "note" : entry.modelData.kind === "image" ? "image" : "film"

                    ClipStrip {
                        anchors.fill: parent
                        previews: root.backend.previews
                        file: entry.modelData.path
                        cover: true
                    }
                }
                Rectangle {
                    width: parent.width
                    height: 64
                    radius: Tokens.radiusControl + 2
                    color: "transparent"
                    border.color: entry.shown || entry.activeFocus ? Tokens.accentFill : "transparent"
                    border.width: 2
                }
                Text {
                    y: 67
                    width: parent.width
                    text: entry.modelData.name
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    color: entry.shown ? Tokens.text : Tokens.muted
                    font.pointSize: Tokens.textHint
                    font.weight: entry.shown ? Font.DemiBold : Font.Normal
                }
                MouseArea {
                    id: entryMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.backend.current = entry.index
                }
                Rectangle {
                    visible: entryMouse.containsMouse || offMouse.containsMouse
                    x: parent.width - width - 7
                    y: 7
                    width: 22
                    height: 22
                    radius: 11
                    color: "#CC1D1D1F"
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Take %1 off the list").arg(entry.modelData.name)
                    Accessible.onPressAction: root.backend.removeFile(entry.index)

                    Icon {
                        anchors.centerIn: parent
                        width: 12
                        height: 12
                        name: "close"
                        color: "#FFFFFF"
                    }
                    MouseArea {
                        id: offMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.backend.removeFile(entry.index)
                    }
                }
            }
            footer: Item {
                width: 70 + Tokens.padMedium
                height: 64

                IconButton {
                    x: Tokens.padMedium
                    y: 3
                    width: 62
                    height: 58
                    bordered: true
                    icon: "plus"
                    label: qsTr("Add more files")
                    onActivated: root.backend.chooseFiles()
                }
            }
        }
    }

    // The options.
    Rectangle {
        id: options

        anchors.right: parent.right
        width: 316
        height: parent.height
        color: Tokens.surface

        Rectangle {
            width: 1
            height: parent.height
            color: Tokens.border
        }
        Flickable {
            anchors.fill: parent
            contentHeight: form.implicitHeight + 2 * form.y
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            Column {
                id: form

                x: 20
                y: 20
                width: parent.width - 2 * x
                spacing: Tokens.padLarge

                Column {
                    width: parent.width
                    spacing: Tokens.space

                    Text {
                        width: parent.width
                        text: root.tool.name
                        wrapMode: Text.Wrap
                        color: Tokens.text
                        font.pointSize: Tokens.textTitle - 2
                        font.weight: Font.DemiBold
                        Accessible.role: Accessible.Heading
                        Accessible.name: text
                    }
                    Text {
                        width: parent.width
                        text: root.tool.about
                        wrapMode: Text.Wrap
                        color: Tokens.muted
                        font.pointSize: Tokens.textBody
                    }
                    Text {
                        visible: root.backend.missing !== ""
                        width: parent.width
                        text: qsTr("Not installed on this computer: %1").arg(root.backend.missing)
                        wrapMode: Text.Wrap
                        color: Tokens.error
                        font.pointSize: Tokens.textBody
                    }
                }
                Repeater {
                    model: root.tool.options

                    Column {
                        id: option

                        required property var modelData
                        readonly property var value: root.value(modelData.key)

                        width: form.width
                        spacing: Tokens.padSmall

                        SectionHeader {
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: option.modelData.label
                        }
                        Grid {
                            id: choices

                            visible: option.modelData.choices !== undefined
                            width: parent.width
                            columns: 3
                            spacing: 6

                            Repeater {
                                model: option.modelData.choices ?? []

                                ChoiceButton {
                                    required property var modelData

                                    width: (choices.width - 2 * choices.spacing) / 3
                                    text: modelData.label
                                    checked: String(option.value) === modelData.value
                                    onChosen: root.setValue(option.modelData.key, modelData.value)
                                }
                            }
                        }
                        Toggle {
                            visible: typeof option.modelData.start === "boolean"
                            label: option.modelData.label
                            checked: option.value === true
                            onToggled: value => root.setValue(option.modelData.key, value)
                        }
                        TextArea {
                            // Follows the handles on the timeline, but not while it is typed in.
                            readonly property string shown: String(option.value ?? "")

                            visible: typeof option.modelData.start === "string" && option.modelData.choices === undefined
                            width: parent.width
                            singleLine: true
                            label: option.modelData.label
                            onShownChanged: if (!editing)
                                text = shown
                            onEdited: text => root.setValue(option.modelData.key, text)
                            onAccepted: root.start()
                            Component.onCompleted: text = shown
                        }
                    }
                }
                Row {
                    visible: root.suiting > 1 && !root.one && !root.joins
                    spacing: Tokens.padSmall

                    CheckBox {
                        anchors.verticalCenter: parent.verticalCenter
                        label: allText.text
                        checked: root.all
                        onToggled: value => root.all = value
                    }
                    Text {
                        id: allText

                        text: qsTr("Do it for all %1 files").arg(root.suiting)
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                    }
                }
                TextButton {
                    width: parent.width
                    height: 44
                    primary: true
                    enabled: root.backend.missing === ""
                    text: root.tool.action
                    onClicked: root.start()
                }
                Text {
                    visible: root.message !== ""
                    width: parent.width
                    text: root.message
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: Tokens.error
                    font.pointSize: Tokens.textBody
                    Accessible.role: Accessible.AlertMessage
                    Accessible.name: text
                }
                Divider {
                    visible: made.visible
                    width: parent.width
                }
                JobList {
                    id: made

                    width: parent.width
                    backend: root.backend
                    without: "file-tools"
                }
            }
        }
    }
}
