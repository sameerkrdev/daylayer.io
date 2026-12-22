// SPDX-License-Identifier: GPL-3.0-or-later
// The timeline of the video editor. Clips follow each other without gaps: dragging one changes the
// order. Texts, pictures and sounds are moved freely, and share a row only while they do not
// overlap. The ends of everything can be dragged.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: root

    required property VideoEditorBackend editor
    required property var project
    required property string kind // What is chosen.
    required property int index
    signal chosen(string kind, int index)
    signal removed

    property real zoom: 60 // Pixels for a second.
    readonly property int laneHeight: 34
    readonly property var rows: [
        {
            kind: "texts",
            name: qsTr("Text"),
            icon: "text",
            color: "#AF52DE",
            hint: ""
        },
        {
            kind: "pictures",
            name: qsTr("Over it"),
            icon: "toFront",
            color: "#FF9F0A",
            hint: ""
        },
        {
            kind: "clips",
            name: qsTr("Video"),
            icon: "film",
            color: "#0A84FF",
            hint: qsTr("Drop videos and pictures here")
        },
        {
            kind: "music",
            name: qsTr("Sound"),
            icon: "sound",
            color: "#30B158",
            hint: qsTr("Drop music here")
        }
    ]
    readonly property real seconds: {
        let end = editor.length;
        for (const text of project.texts)
            end = Math.max(end, text.to);
        for (const music of project.music)
            end = Math.max(end, music.at + music.to - music.from);
        return end;
    }

    function startOf(kind: string, item: var): real {
        return kind === "clips" ? item.start : (kind === "music" ? item.at : item.from);
    }
    function lengthOf(kind: string, item: var): real {
        return kind === "clips" ? item.length : item.to - item.from;
    }
    // The lane of each item, so that none covers another.
    function lanesOf(kind: string): var {
        const ends = [];
        return project[kind].map(item => {
            const start = startOf(kind, item);
            let lane = kind === "clips" ? 0 : ends.findIndex(end => end <= start + 0.001);
            if (lane < 0)
                lane = ends.length;
            ends[lane] = start + lengthOf(kind, item);
            return lane;
        });
    }
    function nameOf(kind: string, item: var): string {
        return kind === "texts" ? item.text.replace(/\n/g, " ") : item.file.split("/").pop();
    }
    function zoomTo(value: real): void {
        zoom = Math.max(2, Math.min(400, value));
    }

    color: Tokens.surface

    Divider {}
    Row {
        id: tools

        x: Tokens.padSmall
        y: 5
        spacing: 2

        IconButton {
            icon: "scissors"
            text: qsTr("Cut")
            label: qsTr("Cut the clip at the playhead (S)")
            enabled: root.editor.length > 0
            onActivated: root.editor.split()
        }
        IconButton {
            icon: "duplicate"
            label: qsTr("Duplicate (Ctrl+D)")
            enabled: root.kind !== ""
            onActivated: root.editor.duplicate(root.kind, root.index)
        }
        IconButton {
            icon: "trash"
            label: qsTr("Remove (Delete)")
            enabled: root.kind !== ""
            onActivated: root.removed()
        }
    }
    Row {
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padSmall
        y: 5
        spacing: 2

        IconButton {
            icon: "minus"
            label: qsTr("Zoom out")
            onActivated: root.zoomTo(root.zoom / 1.5)
        }
        IconButton {
            icon: "plus"
            label: qsTr("Zoom in")
            onActivated: root.zoomTo(root.zoom * 1.5)
        }
        IconButton {
            icon: "fullscreen"
            label: qsTr("Show all of it")
            onActivated: root.zoomTo((flick.width - 40) / Math.max(1, root.seconds))
        }
    }

    Flickable {
        id: rowsFlick

        y: 42
        width: parent.width
        height: parent.height - y
        contentHeight: ruler.height + names.implicitHeight + Tokens.padSmall
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: names

            y: ruler.height
            width: 92

            Repeater {
                model: root.rows

                Item {
                    id: rowName

                    required property var modelData

                    width: names.width
                    height: root.laneHeight * Math.max(1, ...root.lanesOf(modelData.kind).map(lane => lane + 1))

                    Icon {
                        x: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        width: 16
                        height: 16
                        name: rowName.modelData.icon
                        color: Tokens.muted
                    }
                    Text {
                        x: 32
                        anchors.verticalCenter: parent.verticalCenter
                        text: rowName.modelData.name
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                }
            }
        }
        Flickable {
            id: flick

            x: names.width
            width: parent.width - x
            height: rowsFlick.contentHeight
            contentWidth: Math.max(width, root.seconds * root.zoom + width / 2)
            clip: true
            interactive: false // A drag moves clips; the wheel and the bar scroll.
            boundsBehavior: Flickable.StopAtBounds

            WheelHandler {
                acceptedModifiers: Qt.ControlModifier
                onWheel: event => root.zoomTo(root.zoom * (event.angleDelta.y > 0 ? 1.2 : 1 / 1.2))
            }
            WheelHandler {
                acceptedModifiers: Qt.NoModifier
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                onWheel: event => {
                    const by = event.pixelDelta.x || event.pixelDelta.y || event.angleDelta.x || event.angleDelta.y;
                    flick.contentX = Math.max(0, Math.min(flick.contentWidth - flick.width, flick.contentX - by));
                }
            }

            // Times; a press or a drag moves the playhead.
            Item {
                id: ruler

                // Steps that leave room for the numbers.
                readonly property real step: [0.5, 1, 2, 5, 10, 30, 60, 300, 600].find(step => step * root.zoom >= 60) ?? 1800

                width: flick.contentWidth
                height: 24

                Repeater {
                    // Only the numbers in sight.
                    model: Math.ceil(flick.width / (ruler.step * root.zoom)) + 1

                    Text {
                        required property int index
                        readonly property real at: (Math.floor(flick.contentX / (ruler.step * root.zoom)) + index) * ruler.step

                        x: at * root.zoom + 4
                        y: 4
                        text: Math.floor(at / 60) + ":" + (at % 60 < 10 ? "0" : "") + at % 60
                        color: Tokens.muted
                        font.pointSize: 8
                        Accessible.ignored: true

                        Rectangle {
                            x: -4
                            y: -4
                            width: 1
                            height: ruler.height
                            color: Tokens.border
                        }
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    preventStealing: true
                    onPressed: mouse => root.editor.seek(mouse.x / root.zoom)
                    onPositionChanged: mouse => root.editor.seek(mouse.x / root.zoom)
                }
            }
            MouseArea {
                y: ruler.height
                width: flick.contentWidth
                height: parent.height - y
                onClicked: mouse => {
                    root.chosen("", -1);
                    root.editor.seek(mouse.x / root.zoom);
                }
            }
            Column {
                y: ruler.height

                Repeater {
                    model: root.rows

                    Item {
                        id: row

                        required property var modelData
                        readonly property string kind: modelData.kind
                        readonly property var lanes: root.lanesOf(kind)

                        width: flick.contentWidth
                        height: root.laneHeight * Math.max(1, ...lanes.map(lane => lane + 1))

                        Rectangle {
                            width: parent.width
                            height: 1
                            color: Tokens.border
                        }
                        Text {
                            visible: row.lanes.length === 0
                            x: Tokens.padSmall
                            anchors.verticalCenter: parent.verticalCenter
                            text: row.modelData.hint
                            color: Tokens.muted
                            font.pointSize: Tokens.textHint
                        }
                        Repeater {
                            // A number, so that a change does not make the items anew during a drag.
                            model: row.lanes.length

                            Rectangle {
                                id: item

                                required property int index
                                readonly property var data_: root.project[row.kind][index] ?? null
                                readonly property bool current: root.kind === row.kind && root.index === index
                                readonly property real start: data_ === null ? 0 : root.startOf(row.kind, data_)
                                readonly property real length: data_ === null ? 0 : root.lengthOf(row.kind, data_)
                                property real carried: 0 // How far a clip is dragged.

                                // `edge` is -1 for the start, 1 for the end and 0 for all of it.
                                function drag(edge: int, was: var, by: real): void {
                                    const values = {};
                                    if (edge === 0 && row.kind === "music") {
                                        values.at = Math.max(0, was.at + by);
                                    } else if (edge === 0) {
                                        values.from = Math.max(0, was.from + by);
                                        values.to = values.from + was.to - was.from;
                                    } else {
                                        const inFile = by * (row.kind === "clips" ? was.speed : 1);
                                        if (edge > 0)
                                            values.to = Math.max(was.from + 0.1, was.to + inFile);
                                        else
                                            values.from = Math.max(0, Math.min(was.to - 0.1, was.from + inFile));
                                        if (edge < 0 && row.kind === "music")
                                            values.at = Math.max(0, was.at + values.from - was.from);
                                    }
                                    root.editor.change(row.kind, index, values);
                                }
                                // Where a dragged clip lands: before the first whose middle is
                                // to the right of it.
                                function land(): void {
                                    const middle = start + length / 2 + carried / root.zoom;
                                    carried = 0;
                                    const clips = root.project.clips;
                                    let to = 0;
                                    for (let i = 0; i < clips.length; ++i)
                                        if (i !== index && clips[i].start + clips[i].length / 2 < middle)
                                            ++to;
                                    if (to !== index) {
                                        root.editor.move(index, to);
                                        root.chosen("clips", to);
                                    }
                                }

                                x: start * root.zoom + carried
                                y: (row.lanes[index] ?? 0) * root.laneHeight + 3
                                z: carried !== 0 ? 1 : 0
                                width: Math.max(4, length * root.zoom - 1)
                                height: root.laneHeight - 6
                                radius: 6
                                color: Qt.alpha(row.modelData.color, current ? 0.55 : 0.32)
                                border.color: activeFocus || current ? Tokens.text : row.modelData.color
                                border.width: activeFocus || current ? 2 : 1
                                activeFocusOnTab: true
                                onActiveFocusChanged: if (activeFocus && !current)
                                    root.chosen(row.kind, index)
                                Accessible.role: Accessible.ListItem
                                Accessible.name: data_ === null ? "" : qsTr("%1: %2").arg(row.modelData.name).arg(root.nameOf(row.kind, data_))
                                Accessible.onPressAction: root.chosen(row.kind, index)

                                Text {
                                    x: 10
                                    width: parent.width - 2 * x
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: item.data_ === null ? "" : root.nameOf(row.kind, item.data_)
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    color: Tokens.text
                                    font.pointSize: 8
                                }
                                // The transition into the next clip.
                                Rectangle {
                                    visible: width > 0
                                    anchors.right: parent.right
                                    width: (item.data_?.over ?? 0) * root.zoom
                                    height: parent.height
                                    radius: 6
                                    color: Qt.alpha(Tokens.text, 0.25)
                                }
                                Repeater {
                                    model: [0, -1, 1]

                                    MouseArea {
                                        id: grip

                                        required property int modelData
                                        property real pressedAt
                                        property var was
                                        property bool dragged: false

                                        function at(mouse: var): real {
                                            return mapToItem(flick.contentItem, mouse.x, 0).x;
                                        }

                                        x: modelData === 1 ? item.width - width : 0
                                        width: modelData === 0 ? item.width : Math.min(8, item.width / 4)
                                        height: item.height
                                        preventStealing: true
                                        cursorShape: modelData === 0 ? Qt.OpenHandCursor : Qt.SizeHorCursor
                                        onPressed: mouse => {
                                            root.chosen(row.kind, item.index);
                                            pressedAt = at(mouse);
                                            was = item.data_;
                                            dragged = false;
                                        }
                                        onPositionChanged: mouse => {
                                            const by = at(mouse) - pressedAt;
                                            if (!dragged && Math.abs(by) < 4)
                                                return;
                                            dragged = true;
                                            if (modelData === 0 && row.kind === "clips")
                                                item.carried = by;
                                            else
                                                item.drag(modelData, was, by / root.zoom);
                                        }
                                        onReleased: mouse => {
                                            if (item.carried !== 0)
                                                item.land();
                                            else if (!dragged)
                                                root.editor.seek(at(mouse) / root.zoom);
                                        }
                                        onCanceled: item.carried = 0
                                    }
                                }
                            }
                        }
                    }
                }
            }
            // The playhead.
            Rectangle {
                x: root.editor.position * root.zoom - 1
                width: 2
                height: flick.height
                color: Tokens.focus
                onXChanged: if (root.editor.playing && (x > flick.contentX + flick.width - 40 || x < flick.contentX))
                    flick.contentX = Math.max(0, Math.min(flick.contentWidth - flick.width, x - 40))

                Rectangle {
                    x: -5
                    width: 12
                    height: 12
                    radius: 4
                    color: Tokens.focus
                }
            }
        }
    }
}
