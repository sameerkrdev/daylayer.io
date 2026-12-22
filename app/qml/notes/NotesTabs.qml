// SPDX-License-Identifier: GPL-3.0-or-later
// The tabs of the notes window (NOT-004). A click chooses one, the middle button closes it, and
// dragging moves it. A dot stands for changes that are not saved.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

ListView {
    id: root

    required property var tabs // As Notes::tabs() gives them.
    required property int current
    readonly property real tabWidth: Math.max(96, Math.min(190, width / Math.max(1, count)))
    property int target: -1 // Where the dragged tab goes.
    signal chosen(int index)
    signal closed(int index)
    signal moved(int from, int to)

    orientation: ListView.Horizontal
    interactive: contentWidth > width
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    model: tabs
    onCurrentChanged: positionViewAtIndex(current, ListView.Contain)
    onModelChanged: positionViewAtIndex(current, ListView.Contain)
    Accessible.role: Accessible.PageTabList
    Accessible.name: qsTr("Open pages and files")

    delegate: Item {
        id: tab

        required property var modelData
        required property int index
        readonly property bool open: index === root.current

        width: root.tabWidth
        height: ListView.view.height
        opacity: mouse.dragging ? 0.6 : 1
        Accessible.role: Accessible.PageTab
        Accessible.name: modelData.unsaved ? qsTr("%1, not saved").arg(modelData.title) : modelData.title
        Accessible.description: modelData.path
        Accessible.selected: open
        Accessible.onPressAction: root.chosen(index)

        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            radius: Tokens.radiusControl
            color: tab.open ? Tokens.selected : (mouse.containsMouse ? Tokens.elevated : "transparent")
        }
        MouseArea {
            id: mouse

            property real from: 0
            property bool dragging: false

            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.MiddleButton
            preventStealing: true
            onPressed: event => from = event.x
            onPositionChanged: event => {
                if (!(pressedButtons & Qt.LeftButton))
                    return;
                dragging = dragging || Math.abs(event.x - from) > 12;
                const x = tab.x + event.x;
                root.target = dragging ? Math.max(0, Math.min(root.count - 1, Math.floor(x / root.tabWidth))) : -1;
            }
            onReleased: event => {
                const to = root.target, was = dragging;
                dragging = false;
                root.target = -1;
                if (event.button === Qt.MiddleButton)
                    root.closed(tab.index);
                else if (!was)
                    root.chosen(tab.index);
                else if (to >= 0 && to !== tab.index)
                    root.moved(tab.index, to);
            }
            onCanceled: {
                dragging = false;
                root.target = -1;
            }
        }
        Text {
            anchors.left: parent.left
            anchors.leftMargin: Tokens.padMedium
            anchors.right: close.left
            anchors.verticalCenter: parent.verticalCenter
            text: (tab.modelData.icon !== "" ? tab.modelData.icon + " " : "") + tab.modelData.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: tab.open ? Tokens.text : Tokens.muted
            font.pointSize: Tokens.textHint
            font.weight: tab.open ? Font.DemiBold : Font.Normal
            Accessible.ignored: true
        }
        // The dot turns into the cross under the mouse.
        Item {
            id: close

            anchors.right: parent.right
            anchors.rightMargin: Tokens.space + 2
            anchors.verticalCenter: parent.verticalCenter
            width: 22
            height: 22

            Rectangle {
                anchors.fill: parent
                radius: 6
                color: closeMouse.containsMouse ? Tokens.fill : "transparent"
            }
            Rectangle {
                visible: tab.modelData.unsaved && !closeMouse.containsMouse
                anchors.centerIn: parent
                width: 8
                height: 8
                radius: 4
                color: Tokens.focus
            }
            Icon {
                visible: closeMouse.containsMouse || !tab.modelData.unsaved && (tab.open || mouse.containsMouse)
                anchors.centerIn: parent
                width: 12
                height: 12
                name: "close"
                color: Tokens.muted
            }
            MouseArea {
                id: closeMouse

                anchors.fill: parent
                hoverEnabled: true
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Close %1").arg(tab.modelData.title)
                Accessible.onPressAction: root.closed(tab.index)
                onClicked: root.closed(tab.index)
            }
        }
        Rectangle {
            visible: root.target === tab.index && !mouse.dragging
            width: 2
            height: parent.height - 8
            y: 4
            color: Tokens.focus
        }
    }
}
