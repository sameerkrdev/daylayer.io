// SPDX-License-Identifier: GPL-3.0-or-later
// The timeline of the video editor. The clips follow each other without gaps: dragging one changes
// the order. Texts, sounds, and pictures and videos over the video have as many tracks as the user
// wants, and move freely. Everything can be dragged to another place or track and by its ends, and
// catches at the ends of the others and at the playhead.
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
    property bool snaps: true
    readonly property int textTracks: project.textTracks
    readonly property int pictureTracks: project.pictureTracks
    readonly property int musicTracks: project.musicTracks
    readonly property var kinds: ({
            texts: {
                name: qsTr("Text"),
                icon: "text",
                color: "#AF52DE",
                height: 30
            },
            pictures: {
                name: qsTr("Overlay"),
                icon: "toFront",
                color: "#FF9F0A",
                height: 46
            },
            clips: {
                name: qsTr("Video"),
                icon: "film",
                color: "#0A84FF",
                height: 66
            },
            music: {
                name: qsTr("Sound"),
                icon: "sound",
                color: "#30B158",
                height: 46
            }
        })
    // The tracks from the top down, as they cover each other: {kind, track, y, height, count}.
    readonly property var rows: {
        const list = [];
        let y = 0;
        const add = (kind, track, count) => {
            list.push({
                kind: kind,
                track: track,
                count: count,
                y: y,
                height: kinds[kind].height
            });
            y += kinds[kind].height;
        };
        for (let track = textTracks - 1; track >= 0; --track)
            add("texts", track, textTracks);
        for (let track = pictureTracks - 1; track >= 0; --track)
            add("pictures", track, pictureTracks);
        add("clips", 0, 1);
        for (let track = 0; track < musicTracks; ++track)
            add("music", track, musicTracks);
        return list;
    }
    readonly property real rowsHeight: rows[rows.length - 1].y + rows[rows.length - 1].height
    readonly property real seconds: {
        let end = editor.length;
        for (const kind of ["texts", "pictures", "music"])
            for (const item of project[kind])
                end = Math.max(end, startOf(kind, item) + lengthOf(kind, item));
        return end;
    }

    // What is dragged: {kind, index, edge, was, start, length, x, y}, or null. `edge` is -1 for its
    // start, 1 for its end and 0 for all of it.
    property var held: null
    property bool moving: false
    property real heldAt: 0 // Where it would begin.
    property var heldRow: null
    property int before: -1 // The clip it would go before.
    property real shift: 0 // By how much the start of a clip was dragged; the others wait.
    property real snapAt: -1
    property bool scrubbing: false
    property point pointer // In the part that scrolls, as seen.

    function startOf(kind: string, item: var): real {
        return kind === "clips" ? item.start : (kind === "texts" ? item.from : item.at);
    }
    function lengthOf(kind: string, item: var): real {
        return item.length ?? item.to - item.from;
    }
    function nameOf(kind: string, item: var): string {
        return kind === "texts" ? item.text.replace(/\n/g, " ") : item.file.split("/").pop();
    }
    function clock(seconds: real): string {
        const tenths = Math.round(seconds * 10);
        return Math.floor(tenths / 600) + ":" + String(Math.floor(tenths / 10) % 60).padStart(2, "0") + "." + tenths % 10;
    }

    // Zooms, with the time that is `x` pixels from the left staying there.
    function zoomAt(value: real, x: real): void {
        const time = (flick.contentX + x) / zoom;
        zoom = Math.max(2, Math.min(600, value));
        scrollTo(time * zoom - x);
    }
    function zoomBy(factor: real): void {
        const x = editor.position * zoom - flick.contentX;
        zoomAt(zoom * factor, x >= 0 && x <= flick.width ? x : flick.width / 2);
    }
    function scrollTo(x: real): void {
        flick.contentX = Math.max(0, Math.min(flick.contentWidth - flick.width, x));
    }

    // The nearest track to a height, of those that take this kind.
    function rowAt(kind: string, y: real): var {
        const own = kind === "clips" || kind === "pictures" ? ["clips", "pictures"] : [kind];
        const away = row => Math.abs(y - row.y - row.height / 2);
        return rows.filter(row => own.includes(row.kind)).reduce((best, row) => away(row) < away(best) ? row : best);
    }
    // How many clips lie before a time, without the one that is dragged.
    function placeOf(time: real): int {
        const except = held !== null && held.kind === "clips" ? held.index : -1;
        return project.clips.filter((clip, i) => i !== except && clip.start + clip.length / 2 < time).length;
    }
    // Where something would land that is dropped here from outside.
    function spotAt(x: real, y: real, sound: bool): var {
        const at = Math.max(0, (flick.contentX + x - names.width) / zoom);
        const row = rowAt(sound ? "music" : "clips", y - rowsFlick.y - ruler.height + rowsFlick.contentY);
        return {
            kind: row.kind,
            track: row.track,
            at: snapped([at], null)[0] ?? at
        };
    }
    // Marks it, while the drag goes on; null when it ends.
    function hover(spot: var): void {
        heldRow = spot === null ? null : rows.find(row => row.kind === spot.kind && row.track === spot.track) ?? null;
        before = spot !== null && spot.kind === "clips" ? placeOf(spot.at) : -1;
        snapAt = spot !== null && spot.kind !== "clips" ? spot.at : -1;
    }

    // [the moved first time, the time it caught at] of the time that is nearest to an end of
    // something, or [] when none is near.
    function snapped(times: var, except: var): var {
        if (!snaps)
            return [];
        const ends = [0, editor.position, ...project.markers];
        for (const kind of ["texts", "pictures", "clips", "music"]) {
            project[kind].forEach((item, i) => {
                if (except === null || except.kind !== kind || except.index !== i)
                    ends.push(startOf(kind, item), startOf(kind, item) + lengthOf(kind, item));
            });
        }
        let best = 8 / zoom;
        let result = [];
        for (const time of times) {
            for (const end of ends) {
                if (Math.abs(end - time) < best) {
                    best = Math.abs(end - time);
                    result = [times[0] + end - time, end];
                }
            }
        }
        return result;
    }

    function press(kind: string, index: int, edge: int, at: point): void {
        chosen(kind, index);
        const item = project[kind][index];
        pointer = at;
        held = {
            kind: kind,
            index: index,
            edge: edge,
            was: item,
            start: startOf(kind, item),
            length: lengthOf(kind, item),
            x: at.x + flick.contentX,
            y: at.y
        };
    }
    function drag(at: point): void {
        pointer = at;
        if (held === null)
            return;
        const x = at.x + flick.contentX;
        if (!moving) {
            if (Math.abs(x - held.x) < 4 && Math.abs(at.y - held.y) < 4)
                return;
            heldRow = rowAt(held.kind, at.y); // Before it moves: it is drawn there.
            heldAt = held.start;
            moving = true;
            editor.hold(true);
        }
        const by = (x - held.x) / zoom;
        if (held.edge !== 0) {
            trim(by);
            return;
        }
        heldRow = rowAt(held.kind, at.y);
        heldAt = Math.max(0, held.start + by);
        if (heldRow.kind === "clips") {
            snapAt = -1;
            before = placeOf(held.kind === "clips" ? heldAt + held.length / 2 : heldAt);
            return;
        }
        before = -1;
        const caught = snapped([heldAt, heldAt + held.length], held);
        heldAt = Math.max(0, caught[0] ?? heldAt);
        snapAt = caught[1] ?? -1;
    }
    function trim(by: real): void {
        const {
            kind,
            index,
            edge,
            was,
            start,
            length
        } = held;
        const wanted = edge < 0 ? start + by : start + length + by;
        const caught = snapped([wanted], held);
        snapAt = caught[1] ?? -1;
        const at = caught[0] ?? wanted;
        const speed = was.speed ?? 1;
        const least = 0.1 * speed;
        const whole = was.whole > 0 ? was.whole : Infinity;
        const values = {};
        if (edge > 0) {
            values.to = Math.max(was.from + least, Math.min(whole, was.to + (at - start - length) * speed));
        } else if (kind === "texts") {
            values.from = Math.max(0, Math.min(was.to - least, at));
        } else {
            // A still picture has no start of its own: it only gets longer or shorter.
            const most = was.to - was.from - least;
            const first = Math.max(was.image ? -Infinity : -was.from, kind === "clips" ? -Infinity : -start * speed);
            const cut = Math.max(first, Math.min(most, (at - start) * speed));
            if (was.image)
                values.to = was.to - cut;
            else
                values.from = was.from + cut;
            if (kind === "clips")
                shift = cut / speed;
            else
                values.at = start + cut / speed;
        }
        editor.change(kind, index, values);
    }
    function drop(): void {
        const {
            kind,
            index,
            edge
        } = held;
        if (!moving) {
            editor.seek((pointer.x + flick.contentX) / zoom);
        } else if (edge === 0 && kind === "clips" && heldRow.kind === "clips") {
            editor.move(index, before);
            chosen(kind, before);
        } else if (edge === 0) {
            const now = editor.moveTo(kind, index, {
                kind: heldRow.kind,
                track: heldRow.track,
                at: heldAt
            });
            chosen(heldRow.kind, now);
        } else if (kind !== "clips") {
            // What got longer may cover another now.
            const item = project[kind][index];
            editor.moveTo(kind, index, {
                kind: kind,
                track: item.track,
                at: startOf(kind, item)
            });
        }
        letGo();
    }
    // Sets a marker at the playhead, or takes away the one there.
    function mark(): void {
        const at = editor.position;
        const others = project.markers.filter(marker => Math.abs(marker - at) * zoom > 4);
        editor.changeProject({
            markers: others.length < project.markers.length ? others : [...others, at]
        });
    }
    function letGo(): void {
        if (moving)
            editor.hold(false);
        moving = false; // First: what is drawn asks for the held one while it moves.
        held = null;
        shift = 0;
        hover(null);
    }

    color: Tokens.surface

    // Goes on scrolling while something is held at the side.
    Timer {
        readonly property real by: root.pointer.x < 30 ? root.pointer.x - 30 : Math.max(0, root.pointer.x - flick.width + 30)

        running: (root.moving || root.scrubbing) && by !== 0
        interval: 16
        repeat: true
        onTriggered: {
            root.scrollTo(flick.contentX + Math.max(-20, Math.min(20, by / 2)));
            if (root.scrubbing)
                root.editor.seek((root.pointer.x + flick.contentX) / root.zoom);
            else
                root.drag(root.pointer);
        }
    }

    Divider {}
    Row {
        id: tools

        x: Tokens.padSmall
        y: 5
        spacing: 2

        IconButton {
            icon: "scissors"
            text: qsTr("Cut")
            label: qsTr("Cut what is chosen at the playhead, or else the clip there (S)")
            enabled: root.editor.length > 0
            onActivated: root.editor.split(root.kind, root.index)
        }
        IconButton {
            icon: "duplicate"
            text: root.width > 1000 ? qsTr("Duplicate") : ""
            label: qsTr("Duplicate (Ctrl+D)")
            enabled: root.kind !== ""
            onActivated: root.editor.duplicate(root.kind, root.index)
        }
        IconButton {
            icon: "trash"
            text: root.width > 1000 ? qsTr("Remove") : ""
            label: qsTr("Remove (Delete)")
            enabled: root.kind !== ""
            onActivated: root.removed()
        }
        IconButton {
            icon: "image"
            text: root.width > 1000 ? qsTr("Freeze") : ""
            label: qsTr("Hold the picture at the playhead for two seconds (F)")
            enabled: root.editor.length > 0
            onActivated: root.editor.freeze()
        }
        IconButton {
            icon: "flag"
            text: root.width > 1000 ? qsTr("Marker") : ""
            label: qsTr("Set or remove a marker at the playhead (M)")
            onActivated: root.mark()
        }
        IconButton {
            icon: "link"
            text: root.width > 1000 ? qsTr("Snap") : ""
            label: qsTr("Catch at the ends of others and at the playhead")
            checked: root.snaps
            onActivated: root.snaps = !root.snaps
        }
        Text {
            height: 32
            leftPadding: Tokens.padSmall
            verticalAlignment: Text.AlignVCenter
            text: root.editor.saved ? qsTr("Saved on this computer") : qsTr("Saving...")
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }
    Row {
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padSmall
        y: 5
        spacing: 2

        IconButton {
            icon: "minus"
            label: qsTr("Zoom out (Ctrl and the wheel, or pinch)")
            onActivated: root.zoomBy(1 / 1.5)
        }
        IconButton {
            icon: "plus"
            label: qsTr("Zoom in (Ctrl and the wheel, or pinch)")
            onActivated: root.zoomBy(1.5)
        }
        IconButton {
            icon: "fullscreen"
            label: qsTr("Show all of it")
            onActivated: {
                root.zoomAt((flick.width - 40) / Math.max(1, root.seconds), 0);
                root.scrollTo(0);
            }
        }
    }

    Flickable {
        id: rowsFlick

        y: 42
        width: parent.width
        height: parent.height - y
        contentHeight: ruler.height + root.rowsHeight + Tokens.padSmall
        clip: true
        interactive: false
        boundsBehavior: Flickable.StopAtBounds

        Item {
            id: names

            y: ruler.height
            width: 132
            height: root.rowsHeight

            Repeater {
                model: root.rows

                Item {
                    id: rowName

                    required property var modelData
                    readonly property var about: root.kinds[modelData.kind]

                    y: modelData.y
                    width: names.width
                    height: modelData.height

                    Icon {
                        x: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        width: 16
                        height: 16
                        name: rowName.about.icon
                        color: Tokens.muted
                    }
                    Text {
                        x: 32
                        width: buttons.x - x
                        anchors.verticalCenter: parent.verticalCenter
                        text: rowName.modelData.count > 1 ? rowName.about.name + " " + (rowName.modelData.track + 1) : rowName.about.name
                        elide: Text.ElideRight
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                    Row {
                        id: buttons

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        visible: rowName.modelData.kind !== "clips"

                        IconButton {
                            visible: rowName.modelData.count > 1
                            width: 24
                            height: 24
                            icon: "close"
                            label: qsTr("Remove %1 %2 and what is on it").arg(rowName.about.name).arg(rowName.modelData.track + 1)
                            onActivated: {
                                root.chosen("", -1);
                                root.editor.removeTrack(rowName.modelData.kind, rowName.modelData.track);
                            }
                        }
                        IconButton {
                            visible: rowName.modelData.track === rowName.modelData.count - 1
                            width: 24
                            height: 24
                            icon: "plus"
                            label: qsTr("Add a track: %1").arg(rowName.about.name)
                            onActivated: root.editor.addTrack(rowName.modelData.kind)
                        }
                    }
                }
            }
        }
        // Covers the names that are scrolled up beside the times.
        Rectangle {
            y: rowsFlick.contentY
            z: 1
            width: names.width
            height: ruler.height
            color: root.color
        }
        Flickable {
            id: flick

            x: names.width
            width: parent.width - x
            height: rowsFlick.contentHeight
            contentWidth: Math.max(width, (root.moving ? Math.max(root.seconds, root.heldAt + root.held.length) : root.seconds) * root.zoom + width / 2)
            clip: true
            interactive: false // A drag moves clips; the wheel and two fingers scroll.
            boundsBehavior: Flickable.StopAtBounds

            // A press on nothing.
            MouseArea {
                y: ruler.height
                width: flick.contentWidth
                height: parent.height - y
                onClicked: mouse => {
                    root.chosen("", -1);
                    root.editor.seek(mouse.x / root.zoom);
                }
            }
            Repeater {
                model: root.rows

                Rectangle {
                    id: lane

                    required property var modelData
                    readonly property bool wanted: root.heldRow !== null && root.heldRow.kind === modelData.kind && root.heldRow.track === modelData.track

                    y: ruler.height + modelData.y
                    width: flick.contentWidth
                    height: modelData.height
                    color: wanted ? Qt.alpha(root.kinds[modelData.kind].color, 0.12) : "transparent"

                    Rectangle {
                        width: parent.width
                        height: 1
                        color: Tokens.border
                    }
                    Text {
                        visible: text !== "" && root.project[lane.modelData.kind].length === 0
                        x: flick.contentX + Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        text: lane.modelData.kind === "clips" ? qsTr("Drop videos and pictures here") : (lane.modelData.kind === "music" && lane.modelData.track === 0 ? qsTr("Drop music here") : "")
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                }
            }
            Repeater {
                model: ["texts", "pictures", "clips", "music"]

                Item {
                    id: group

                    required property string modelData
                    readonly property string kind: modelData

                    y: ruler.height

                    Repeater {
                        // A number, so that a change does not make the items anew during a drag.
                        model: root.project[group.kind].length

                        Rectangle {
                            id: item

                            required property int index
                            readonly property var data_: root.project[group.kind][index] ?? null
                            readonly property var about: root.kinds[group.kind]
                            readonly property bool current: root.kind === group.kind && root.index === index
                            readonly property real length: data_ === null ? 0 : root.lengthOf(group.kind, data_)
                            readonly property bool carried: root.moving && root.held.edge === 0 && root.held.kind === group.kind && root.held.index === index
                            readonly property real start: {
                                if (data_ === null)
                                    return 0;
                                if (carried)
                                    return root.heldAt;
                                const late = group.kind === "clips" && root.shift !== 0 && index >= root.held.index;
                                return root.startOf(group.kind, data_) + (late ? root.shift : 0);
                            }
                            readonly property var row: carried ? root.heldRow : (root.rows.find(row => row.kind === group.kind && row.track === (data_?.track ?? 0)) ?? root.rows[0])
                            // The part in sight.
                            readonly property real skipped: Math.max(0, flick.contentX - x)
                            readonly property real shown: Math.min(width, flick.contentX + flick.width - x) - skipped

                            x: start * root.zoom
                            y: row.y + 2
                            z: carried ? 2 : (current ? 1 : 0)
                            width: Math.max(4, length * root.zoom - 1)
                            height: row.height - 4
                            radius: 6
                            opacity: carried ? 0.8 : 1
                            color: Qt.tint(Tokens.surface, Qt.alpha(about.color, current ? 0.5 : 0.32))
                            activeFocusOnTab: true
                            onActiveFocusChanged: if (activeFocus && !current)
                                root.chosen(group.kind, index)
                            Accessible.role: Accessible.ListItem
                            Accessible.name: data_ === null ? "" : qsTr("%1: %2").arg(about.name).arg(root.nameOf(group.kind, data_))
                            Accessible.onPressAction: root.chosen(group.kind, index)

                            ClipStrip {
                                visible: group.kind !== "texts" && item.shown > 0
                                x: item.skipped
                                y: 1
                                width: Math.max(0, item.shown)
                                height: parent.height - 2
                                previews: root.editor.previews
                                file: item.data_?.file ?? ""
                                from: item.data_?.from ?? 0
                                perPixel: (item.data_?.speed ?? 1) / root.zoom
                                skipped: item.skipped
                                wave: group.kind === "music" ? 1 : 0.35
                                waveColor: item.about.color
                            }
                            // The transition into the next clip.
                            Rectangle {
                                visible: width > 0
                                anchors.right: parent.right
                                width: (item.data_?.over ?? 0) * root.zoom
                                height: parent.height
                                radius: 6
                                color: Qt.alpha(Tokens.text, 0.35)
                            }
                            Rectangle {
                                visible: item.shown > 24 && name.text !== ""
                                x: item.skipped + 8
                                y: group.kind === "texts" ? (parent.height - height) / 2 : 3
                                width: Math.min(name.implicitWidth + 8, item.shown - 16)
                                height: name.implicitHeight + 2
                                radius: 4
                                color: group.kind === "texts" ? "transparent" : Qt.alpha(Tokens.surface, 0.8)

                                Text {
                                    id: name

                                    x: 4
                                    y: 1
                                    width: parent.width - 8
                                    text: item.data_ === null ? "" : root.nameOf(group.kind, item.data_)
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    color: Tokens.text
                                    font.pointSize: 8
                                }
                            }
                            Rectangle {
                                anchors.fill: parent
                                radius: 6
                                color: "transparent"
                                border.color: item.activeFocus || item.current ? Tokens.text : item.about.color
                                border.width: item.activeFocus || item.current ? 2 : 1
                            }
                            Repeater {
                                model: [0, -1, 1]

                                MouseArea {
                                    id: grip

                                    required property int modelData

                                    function at(mouse: var): point {
                                        const point = mapToItem(flick, mouse.x, mouse.y);
                                        return Qt.point(point.x, point.y - ruler.height);
                                    }

                                    x: modelData === 1 ? item.width - width : 0
                                    width: modelData === 0 ? item.width : Math.min(10, item.width / 4)
                                    height: item.height
                                    preventStealing: true
                                    hoverEnabled: modelData !== 0
                                    cursorShape: modelData !== 0 ? Qt.SizeHorCursor : (item.carried ? Qt.ClosedHandCursor : Qt.OpenHandCursor)
                                    onPressed: mouse => root.press(group.kind, item.index, modelData, at(mouse))
                                    onPositionChanged: mouse => {
                                        if (pressed)
                                            root.drag(at(mouse));
                                    }
                                    onReleased: root.drop()
                                    onCanceled: root.letGo()

                                    Rectangle {
                                        visible: grip.modelData !== 0 && (grip.containsMouse || item.current) && item.width > 30
                                        anchors.centerIn: parent
                                        width: 3
                                        height: parent.height / 2
                                        radius: 1.5
                                        color: Tokens.text
                                    }
                                }
                            }
                        }
                    }
                }
            }
            // Between which clips it would go.
            Rectangle {
                readonly property var others: root.project.clips.filter((clip, i) => root.held === null || root.held.kind !== "clips" || root.held.index !== i)
                readonly property var next: others[root.before] ?? null
                readonly property var last: others[others.length - 1] ?? null
                readonly property var row: root.rows.find(row => row.kind === "clips")

                visible: root.before >= 0
                x: (next !== null ? next.start : (last !== null ? last.start + last.length : 0)) * root.zoom - 2
                y: ruler.height + row.y
                z: 3
                width: 4
                height: row.height
                radius: 2
                color: Tokens.accentFill
            }
            // Where it caught.
            Rectangle {
                visible: root.snapAt >= 0
                x: root.snapAt * root.zoom
                y: ruler.height
                z: 3
                width: 1
                height: root.rowsHeight
                color: Tokens.accentFill
            }
            // How long it is now, or where it begins.
            Rectangle {
                visible: root.moving
                x: Math.max(flick.contentX, Math.min(flick.contentX + flick.width - width, flick.contentX + root.pointer.x + 12))
                y: ruler.y + ruler.height + 2
                z: 5
                width: said.implicitWidth + 12
                height: said.implicitHeight + 4
                radius: 4
                color: Tokens.text

                Text {
                    id: said

                    readonly property var item: root.moving ? root.project[root.held.kind][root.held.index] ?? null : null

                    x: 6
                    y: 2
                    text: item === null ? "" : root.clock(root.held.edge === 0 ? root.heldAt : root.lengthOf(root.held.kind, item))
                    color: Tokens.surface
                    font.pointSize: 8
                }
            }

            // Times; a press or a drag moves the playhead. It stays when the tracks scroll.
            Rectangle {
                id: ruler

                // Steps that leave room for the numbers.
                readonly property real step: [0.1, 0.2, 0.5, 1, 2, 5, 10, 30, 60, 300, 600].find(step => step * root.zoom >= 60) ?? 1800

                y: rowsFlick.contentY
                z: 4
                width: flick.contentWidth
                height: 24
                color: root.color

                Repeater {
                    // Only the numbers in sight.
                    model: Math.max(0, Math.ceil(flick.width / (ruler.step * root.zoom)) + 1)

                    Text {
                        required property int index
                        readonly property real at: (Math.floor(flick.contentX / (ruler.step * root.zoom)) + index) * ruler.step
                        readonly property real rest: at % 60

                        x: at * root.zoom + 4
                        y: 4
                        text: Math.floor(at / 60 + 0.0001) + ":" + (rest < 9.95 ? "0" : "") + (ruler.step < 1 ? rest.toFixed(1) : Math.round(rest))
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
                Repeater {
                    model: root.project.markers

                    Rectangle {
                        required property real modelData

                        x: modelData * root.zoom - 4
                        y: ruler.height - 9
                        width: 8
                        height: 8
                        rotation: 45
                        color: "#FF9F0A"
                        Accessible.role: Accessible.StaticText
                        Accessible.name: qsTr("Marker at %1 seconds").arg(modelData.toFixed(1))
                    }
                }
                MouseArea {
                    function scrub(mouse: var): void {
                        root.pointer = Qt.point(mouse.x - flick.contentX, 0);
                        root.editor.seek(Math.max(0, mouse.x / root.zoom));
                    }

                    anchors.fill: parent
                    preventStealing: true
                    onPressed: mouse => {
                        scrub(mouse);
                        root.scrubbing = true;
                    }
                    onPositionChanged: mouse => scrub(mouse)
                    onReleased: root.scrubbing = false
                    onCanceled: root.scrubbing = false
                }
            }
            // The playhead.
            Rectangle {
                x: root.editor.position * root.zoom - 1
                z: 4
                width: 2
                height: flick.height
                color: Tokens.focus
                onXChanged: if (root.editor.playing && (x > flick.contentX + flick.width - 40 || x < flick.contentX))
                    root.scrollTo(x - 40)

                Rectangle {
                    x: -5
                    y: rowsFlick.contentY
                    width: 12
                    height: 12
                    radius: 4
                    color: Tokens.focus
                }
            }
        }
        // Above all of it, only for the wheel and two fingers.
        MouseArea {
            x: names.width
            y: rowsFlick.contentY
            z: 2
            width: flick.width
            height: rowsFlick.height
            acceptedButtons: Qt.NoButton
            onWheel: wheel => {
                // Touchpads tell pixels, a wheel tells steps of 120.
                const x = wheel.pixelDelta.x || wheel.angleDelta.x;
                const y = wheel.pixelDelta.y || wheel.angleDelta.y;
                const room = rowsFlick.contentHeight - rowsFlick.height;
                if (wheel.modifiers & Qt.ControlModifier)
                    root.zoomAt(root.zoom * Math.pow(1.2, wheel.angleDelta.y / 120), wheel.x);
                else if (Math.abs(x) > Math.abs(y) || (wheel.modifiers & Qt.ShiftModifier) || room <= 0)
                    root.scrollTo(flick.contentX - (Math.abs(x) > Math.abs(y) ? x : y));
                else
                    rowsFlick.contentY = Math.max(0, Math.min(room, rowsFlick.contentY - y));
            }
        }
        PinchHandler {
            property real begin: 1

            target: null
            onActiveChanged: begin = root.zoom
            onActiveScaleChanged: if (active)
                root.zoomAt(begin * activeScale, centroid.position.x - names.width)
        }
    }
}
