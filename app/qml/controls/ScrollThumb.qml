// SPDX-License-Identifier: GPL-3.0-or-later
// A scroll bar as macOS has it: it lies over the content, comes while that moves or the pointer is
// at the edge, and can be dragged. Put it into a Flickable or a ListView. There the mouse no longer
// drags the content, as nowhere else on a desktop; the wheel, the touchpad and a finger still do.
import QtQuick
import Daylayer

Item {
    id: bar

    property Flickable view
    readonly property bool needed: view !== null && view.visibleArea.heightRatio < 0.999
    readonly property real thumb: Math.max(32, height * (view?.visibleArea.heightRatio ?? 1))
    readonly property real most: Math.max(1, (view?.contentHeight ?? 0) - (view?.height ?? 0))

    visible: needed
    z: 100
    width: 14
    Accessible.ignored: true // Keys and the wheel scroll the page itself.
    Component.onCompleted: {
        // What is written inside a Flickable belongs to its content, which moves; a ListView keeps it.
        view = (parent as Flickable) ?? parent.parent as Flickable;
        view.acceptedButtons = Qt.NoButton;
        parent = view;
    }
    anchors.right: view && parent === view ? parent.right : undefined
    anchors.top: view && parent === view ? parent.top : undefined
    anchors.bottom: view && parent === view ? parent.bottom : undefined

    Connections {
        target: bar.view

        function onContentYChanged() {
            rest.restart();
        }
    }
    Timer {
        id: rest

        interval: 900
    }
    Rectangle {
        anchors.right: parent.right
        anchors.rightMargin: 3
        y: 3 + (bar.view?.visibleArea.yPosition ?? 0) / Math.max(0.001, 1 - (bar.view?.visibleArea.heightRatio ?? 0)) * (bar.height - bar.thumb - 6)
        width: mouse.containsMouse || mouse.pressed ? 8 : 6
        height: bar.thumb
        radius: width / 2
        color: Tokens.text
        opacity: mouse.pressed ? 0.55 : rest.running || mouse.containsMouse ? 0.35 : 0

        Behavior on opacity {
            Glide {}
        }
        Behavior on width {
            Glide {}
        }
    }
    MouseArea {
        id: mouse

        property real from
        property real at

        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
        onPressed: event => {
            from = bar.view.contentY;
            at = event.y;
        }
        onPositionChanged: event => {
            if (!pressed)
                return;
            const moved = (event.y - at) / Math.max(1, bar.height - bar.thumb - 6) * bar.most;
            bar.view.contentY = Math.max(bar.view.originY, Math.min(bar.view.originY + bar.most, from + moved));
        }
    }
}
