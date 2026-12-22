// SPDX-License-Identifier: GPL-3.0-or-later
// The layout editor (WRK-004): the places of a layout on a picture of the screen. A click splits a
// place, Ctrl+click the other way, a right-click takes it away; Shift+click chooses more of them to
// merge; the lines between them are dragged. All of it works from the keyboard too: Tab, S, Shift+S, M, the arrows on a line, Delete, Ctrl+Z, Ctrl+S.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property TilingBackend backend
    required property var start // One of backend.layouts.
    required property bool asNew
    property var zones: []
    property var undone: [] // The zones before each change, the last one last.
    property var chosen: [] // Indexes of zones.
    property string screenKey
    property string message
    property bool asking: false // Whether to keep the changes.
    readonly property var screenNow: backend.screens.find(one => one.key === screenKey) ?? backend.screens[0] ?? null
    readonly property bool changed: undone.length > 0 || nameBox.text !== firstName
    readonly property string firstName: asNew && start.name ? qsTr("My %1").arg(start.name) : (start.name ?? "")

    function change(next: var): void {
        if (next.length === 0) {
            message = qsTr("That does not work here: a place would get too small, or it would be no rectangle.");
            return;
        }
        message = "";
        undone = undone.concat([zones]);
        zones = next;
        chosen = chosen.filter(index => index < next.length);
    }
    function undo(): void {
        if (undone.length === 0)
            return;
        zones = undone[undone.length - 1];
        undone = undone.slice(0, -1);
        chosen = [];
        message = "";
    }
    function choose(index: int, more: bool): void {
        message = "";
        if (!more)
            chosen = [index];
        else
            chosen = chosen.includes(index) ? chosen.filter(one => one !== index) : chosen.concat([index]);
    }
    function split(sideBySide: bool): void {
        if (chosen.length === 0)
            return;
        change(backend.split(zones, chosen[0], sideBySide));
        // The boxes are new ones now.
        Qt.callLater(() => boxes.itemAt(root.chosen[0])?.forceActiveFocus());
    }
    // The longer side in two, or the other one.
    function splitAt(index: int, otherWay: bool): void {
        chosen = [index];
        split(wide(index) !== otherWay);
    }
    function wide(index: int): bool {
        const ratio = screenNow ? screenNow.width / Math.max(1, screenNow.height) : 16 / 9;
        return zones[index].width * ratio >= zones[index].height;
    }
    // Its space goes to the one beside it, or to more of them when none has the same side.
    function removeAt(index: int): void {
        for (let i = 0; i < zones.length; i++) {
            const next = i === index ? [] : backend.merge(zones, [index, i]);
            if (next.length === zones.length - 1) {
                chosen = [];
                change(next);
                return;
            }
        }
        const zone = zones[index];
        const line = backend.lines(zones).find(one => one.vertical ? [zone.x, zone.x + zone.width].some(x => Math.abs(x - one.at) < 0.001) && one.from < zone.y + zone.height && one.to > zone.y : [zone.y, zone.y + zone.height].some(y => Math.abs(y - one.at) < 0.001) && one.from < zone.x + zone.width && one.to > zone.x);
        chosen = [];
        change(line ? backend.deleteLine(zones, line) : []);
    }
    function merge(): void {
        if (chosen.length < 2)
            return;
        const first = Math.min(...chosen);
        change(backend.merge(zones, chosen));
        if (message === "") {
            chosen = [first];
            Qt.callLater(() => boxes.itemAt(first)?.forceActiveFocus());
        }
    }
    function stepLine(index: int, by: real): void {
        const line = handles.shown[index];
        const next = backend.moveLine(zones, line, line.at + by, false);
        if (next.length === 0)
            return;
        change(next);
        Qt.callLater(() => handles.itemAt(index)?.forceActiveFocus());
    }
    function save(): void {
        message = backend.saveLayout(asNew ? "" : start.id, nameBox.text, zones, screenNow?.key ?? "");
        if (message === "")
            hide();
        else
            asking = false;
    }
    function leave(): void {
        if (changed && !asking)
            asking = true;
        else
            hide();
    }

    title: asNew ? qsTr("New layout") : qsTr("Edit layout")
    width: 960
    height: 680
    minimumWidth: 760
    minimumHeight: 560
    color: Tokens.canvas
    visible: false

    onZonesChanged: if (!handles.dragging)
        handles.shown = backend.lines(zones)
    onClosing: close => {
        if (changed && !asking) {
            close.accepted = false;
            asking = true;
        }
    }
    Component.onCompleted: {
        zones = start.zones ?? [
            {
                x: 0,
                y: 0,
                width: 1,
                height: 1
            }
        ];
        nameBox.text = firstName;
        screenKey = (backend.screens.find(one => one.layout === start.id) ?? backend.screens[0])?.key ?? "";
    }

    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: !nameBox.editing
        onActivated: root.undo()
    }
    Shortcut {
        sequence: "Ctrl+S"
        onActivated: root.save()
    }
    Shortcut {
        sequence: "S"
        enabled: !nameBox.editing
        onActivated: root.split(true)
    }
    Shortcut {
        sequence: "Shift+S"
        enabled: !nameBox.editing
        onActivated: root.split(false)
    }
    Shortcut {
        sequence: "M"
        enabled: !nameBox.editing
        onActivated: root.merge()
    }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (root.asking)
                root.asking = false;
            else
                root.leave();
        }
    }

    Row {
        id: head

        x: Tokens.padLarge
        y: Tokens.padLarge
        spacing: Tokens.padMedium

        TextArea {
            id: nameBox

            width: 260
            height: 34
            singleLine: true
            tabMoves: true
            label: qsTr("Name of the layout")
            onAccepted: root.save()
        }
        TextButton {
            anchors.verticalCenter: parent.verticalCenter
            visible: root.backend.screens.length > 0
            icon: "monitor"
            text: qsTr("Try it")
            label: qsTr("Try it: shows the places on the screen for two seconds")
            onClicked: root.backend.tryLayout(root.screenNow?.key ?? "", nameBox.text, root.zones)
        }
    }

    // Which screen it is for.
    Row {
        id: monitors

        visible: root.backend.screens.length > 1
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: head.bottom
        anchors.topMargin: Tokens.padMedium
        height: visible ? 112 : 0
        spacing: Tokens.padMedium

        Repeater {
            model: root.backend.screens

            Rectangle {
                id: monitor

                required property var modelData
                readonly property bool current: root.screenNow?.key === modelData.key

                width: 180
                height: 112
                radius: Tokens.radiusCard
                color: monitorMouse.containsMouse ? Tokens.elevated : Tokens.surface
                border.width: current || activeFocus ? 2 : 1
                border.color: current || activeFocus ? Tokens.focus : Tokens.border
                activeFocusOnTab: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: qsTr("For %1").arg(modelData.name)
                Accessible.checked: current
                Accessible.onPressAction: root.screenKey = modelData.key
                Keys.onSpacePressed: root.screenKey = modelData.key

                Column {
                    anchors.centerIn: parent
                    width: parent.width - 2 * Tokens.padSmall
                    spacing: Tokens.space

                    Icon {
                        anchors.horizontalCenter: parent.horizontalCenter
                        name: "monitor"
                        color: Tokens.text
                    }
                    Text {
                        width: parent.width
                        text: monitor.modelData.name
                        textFormat: Text.PlainText
                        color: Tokens.text
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignHCenter
                        font.pointSize: Tokens.textBody
                    }
                    Text {
                        width: parent.width
                        text: qsTr("%1 × %2").arg(monitor.modelData.width).arg(monitor.modelData.height)
                        color: Tokens.muted
                        horizontalAlignment: Text.AlignHCenter
                        font.pointSize: Tokens.textHint
                    }
                }
                MouseArea {
                    id: monitorMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.screenKey = monitor.modelData.key
                }
            }
        }
    }

    Item {
        id: stage

        anchors.top: monitors.bottom
        anchors.topMargin: Tokens.padMedium
        anchors.bottom: hint.top
        anchors.bottomMargin: Tokens.padSmall
        x: Tokens.padLarge
        width: parent.width - 2 * x

        Rectangle {
            id: board

            readonly property real ratio: root.screenNow ? root.screenNow.width / Math.max(1, root.screenNow.height) : 16 / 9

            anchors.centerIn: parent
            width: Math.min(stage.width, stage.height * ratio)
            height: width / ratio
            radius: Tokens.radiusCard
            color: Tokens.side
            border.color: Tokens.border

            Repeater {
                id: boxes

                model: root.zones

                Rectangle {
                    id: zone

                    required property var modelData
                    required property int index
                    readonly property bool on: root.chosen.includes(index)

                    x: modelData.x * board.width + 3
                    y: modelData.y * board.height + 3
                    width: modelData.width * board.width - 6
                    height: modelData.height * board.height - 6
                    radius: 8
                    color: on ? Tokens.selected : (zoneMouse.containsMouse ? Tokens.elevated : Tokens.surface)
                    border.width: on || activeFocus ? 2 : 1
                    border.color: on || activeFocus ? Tokens.focus : Tokens.border
                    activeFocusOnTab: true
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: qsTr("Place %1, %2").arg(index + 1).arg(size.text)
                    Accessible.checked: on
                    Accessible.onPressAction: root.choose(index, false)
                    onActiveFocusChanged: if (activeFocus && root.chosen.length < 2)
                        root.choose(index, false)
                    Keys.onSpacePressed: event => root.choose(index, (event.modifiers & Qt.ShiftModifier) !== 0 || root.chosen.length > 0)

                    MouseArea {
                        id: zoneMouse

                        anchors.fill: parent
                        property bool otherWay: false

                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onPositionChanged: mouse => otherWay = (mouse.modifiers & Qt.ControlModifier) !== 0
                        onClicked: mouse => {
                            if (mouse.button === Qt.RightButton)
                                root.removeAt(zone.index);
                            else if (mouse.modifiers & Qt.ShiftModifier)
                                root.choose(zone.index, true);
                            else
                                root.splitAt(zone.index, (mouse.modifiers & Qt.ControlModifier) !== 0);
                        }
                    }
                    // Where a click would split it.
                    Rectangle {
                        readonly property bool upright: (zone.modelData.width * board.ratio >= zone.modelData.height) !== zoneMouse.otherWay

                        visible: zoneMouse.containsMouse
                        anchors.centerIn: parent
                        width: upright ? 2 : parent.width - 16
                        height: upright ? parent.height - 16 : 2
                        radius: 1
                        color: Tokens.accentFill
                        opacity: 0.5
                    }
                    Column {
                        anchors.centerIn: parent
                        spacing: 2

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: zone.index + 1
                            color: Tokens.text
                            font.pixelSize: 28
                            font.weight: Font.DemiBold
                        }
                        Text {
                            id: size

                            visible: zone.width > implicitWidth && zone.height > 70
                            text: {
                                const part = qsTr("%1 × %2 %").arg(Math.round(zone.modelData.width * 100)).arg(Math.round(zone.modelData.height * 100));
                                if (!root.screenNow)
                                    return part;
                                return part + "\n" + qsTr("%1 × %2 px").arg(Math.round(zone.modelData.width * root.screenNow.width)).arg(Math.round(zone.modelData.height * root.screenNow.height));
                            }
                            color: Tokens.muted
                            horizontalAlignment: Text.AlignHCenter
                            font.pointSize: Tokens.textHint
                        }
                    }
                }
            }
            Repeater {
                id: handles

                property var shown: []
                property bool dragging: false // `shown` stays, so that the line does too.
                property var before: [] // The zones when the drag began.

                model: shown

                Item {
                    id: line

                    required property var modelData
                    required property int index
                    readonly property bool vertical: modelData.vertical
                    property real at: modelData.at

                    visible: !handles.dragging || lineMouse.pressed
                    x: vertical ? at * board.width - 12 : modelData.from * board.width
                    y: vertical ? modelData.from * board.height : at * board.height - 12
                    width: vertical ? 24 : (modelData.to - modelData.from) * board.width
                    height: vertical ? (modelData.to - modelData.from) * board.height : 24
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Splitter
                    Accessible.name: vertical ? qsTr("Line at %1 % from the left").arg(Math.round(at * 100)) : qsTr("Line at %1 % from the top").arg(Math.round(at * 100))
                    Keys.onPressed: event => {
                        const by = (event.modifiers & Qt.ShiftModifier) ? 0.05 : 0.01;
                        const back = vertical ? Qt.Key_Left : Qt.Key_Up;
                        const on = vertical ? Qt.Key_Right : Qt.Key_Down;
                        event.accepted = true;
                        if (event.key === back)
                            root.stepLine(index, -by);
                        else if (event.key === on)
                            root.stepLine(index, by);
                        else if (event.key === Qt.Key_Delete)
                            root.change(root.backend.deleteLine(root.zones, modelData));
                        else
                            event.accepted = false;
                    }

                    Rectangle {
                        anchors.centerIn: parent
                        width: line.vertical ? 6 : 48
                        height: line.vertical ? 48 : 6
                        radius: 3
                        color: line.activeFocus || lineMouse.containsMouse || lineMouse.pressed ? Tokens.focus : Tokens.muted
                    }
                    MouseArea {
                        id: lineMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        preventStealing: true
                        cursorShape: line.vertical ? Qt.SplitHCursor : Qt.SplitVCursor
                        onPressed: {
                            handles.before = root.zones;
                            line.forceActiveFocus();
                        }
                        onPositionChanged: mouse => {
                            if (!pressed)
                                return;
                            const point = mapToItem(board, mouse.x, mouse.y);
                            const to = line.vertical ? point.x / board.width : point.y / board.height;
                            const next = root.backend.moveLine(handles.before, line.modelData, to, true);
                            if (next.length === 0)
                                return;
                            handles.dragging = true;
                            const moved = handles.before.findIndex((zone, index) => next[index].width !== zone.width || next[index].height !== zone.height);
                            if (moved >= 0) {
                                const zone = handles.before[moved];
                                const end = line.vertical ? zone.x + zone.width : zone.y + zone.height;
                                const atEnd = Math.abs(end - line.modelData.at) < 0.001;
                                const now = next[moved];
                                if (line.vertical)
                                    line.at = atEnd ? now.x + now.width : now.x;
                                else
                                    line.at = atEnd ? now.y + now.height : now.y;
                            }
                            root.zones = next;
                        }
                        onReleased: {
                            if (!handles.dragging)
                                return;
                            const next = root.zones;
                            root.zones = handles.before;
                            handles.dragging = false;
                            root.change(next);
                        }
                    }
                }
            }
        }
    }

    Text {
        id: hint

        anchors.bottom: bar.top
        anchors.bottomMargin: Tokens.padSmall
        x: Tokens.padLarge
        width: parent.width - 2 * x
        text: root.message !== "" ? root.message : qsTr("Click a place to split it, Ctrl+click for the other way, right-click to take it away. Drag a line to move it. Shift+click chooses places to merge.")
        color: root.message !== "" ? Tokens.error : Tokens.muted
        wrapMode: Text.Wrap
        font.pointSize: Tokens.textHint
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }

    Item {
        id: bar

        anchors.bottom: parent.bottom
        anchors.bottomMargin: Tokens.padLarge
        x: Tokens.padLarge
        width: parent.width - 2 * x
        height: 32

        Row {
            visible: !root.asking
            spacing: Tokens.padSmall

            TextButton {
                enabled: root.chosen.length > 0
                icon: "vertical"
                text: qsTr("Split left and right")
                onClicked: root.split(true)
            }
            TextButton {
                enabled: root.chosen.length > 0
                icon: "horizontal"
                text: qsTr("Split top and bottom")
                onClicked: root.split(false)
            }
            TextButton {
                enabled: root.chosen.length > 1
                text: qsTr("Merge")
                onClicked: root.merge()
            }
            TextButton {
                enabled: root.undone.length > 0
                icon: "undo"
                text: qsTr("Undo")
                onClicked: root.undo()
            }
        }
        Text {
            visible: root.asking
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Keep your changes to “%1”?").arg(nameBox.text)
            textFormat: Text.PlainText
            color: Tokens.text
            font.pointSize: Tokens.textBody
        }
        Row {
            anchors.right: parent.right
            spacing: Tokens.padSmall

            TextButton {
                visible: root.asking
                text: qsTr("Don't keep")
                onClicked: root.hide()
            }
            TextButton {
                text: root.asking ? qsTr("Go on editing") : qsTr("Cancel")
                onClicked: {
                    if (root.asking)
                        root.asking = false;
                    else
                        root.leave();
                }
            }
            TextButton {
                primary: true
                text: qsTr("Save")
                onClicked: root.save()
            }
        }
    }
}
