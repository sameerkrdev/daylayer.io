// SPDX-License-Identifier: GPL-3.0-or-later
// The small bar of focus time: the goal, the time that is left (or spent, without an end), pause,
// more time and finish. It says when a blocked app was started and offers to snooze it.
//
// Its own window, in the recording toolbar's process, as large as its panel (ADR 0008). C++ says
// what changes; the seconds between are counted here.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property RecordingBackend backend
    readonly property var session: backend.options
    readonly property bool paused: session.paused === true
    readonly property bool onBreak: session.onBreak === true
    readonly property bool blocked: (session.blocked ?? "") !== "" && !paused && !onBreak
    property int seconds: 0
    readonly property string clock: {
        const pad = n => String(n).padStart(2, "0");
        const hours = Math.floor(seconds / 3600);
        return (hours > 0 ? hours + ":" + pad(Math.floor(seconds / 60) % 60) : Math.floor(seconds / 60)) + ":" + pad(seconds % 60);
    }
    readonly property string state: {
        if (paused)
            return qsTr("Paused");
        if (onBreak)
            return qsTr("Break");
        const round = session.rounds > 1 ? qsTr("Round %1 of %2").arg(session.round).arg(session.rounds) : "";
        return [session.goal || (round ? "" : qsTr("Focus time")), round].filter(t => t !== "").join(" · ");
    }

    function tell(what) {
        backend.tellRecorder("focus " + what);
    }

    title: qsTr("Daylayer focus time")
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    width: bar.width
    height: bar.height
    onSessionChanged: seconds = session.seconds ?? 0
    Component.onCompleted: seconds = session.seconds ?? 0

    Timer {
        interval: 1000
        repeat: true
        running: root.visible && !root.paused
        onTriggered: root.seconds = Math.max(0, root.seconds + (root.session.timed ? -1 : 1))
    }

    Panel {
        id: bar

        movable: true
        movesWindow: true

        Row {
            spacing: Tokens.space

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 10
                height: 10
                radius: 5
                color: root.blocked ? Tokens.error : (root.paused || root.onBreak ? Tokens.muted : Tokens.focus)
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                leftPadding: Tokens.space
                width: Math.min(implicitWidth, 260)
                text: root.blocked ? qsTr("%1 is blocked").arg(root.session.blocked) : root.state
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textBody
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
            Text {
                visible: !root.blocked
                anchors.verticalCenter: parent.verticalCenter
                leftPadding: Tokens.space
                rightPadding: Tokens.space
                text: root.clock
                color: root.paused ? Tokens.muted : Tokens.text
                font.pointSize: Tokens.textBody
                font.weight: Font.DemiBold
                font.features: {
                    "tnum": 1
                }
                Accessible.role: Accessible.StaticText
                Accessible.name: root.session.timed ? qsTr("%1 left").arg(text) : text
            }
            IconButton {
                visible: root.blocked && root.session.snooze > 0
                text: qsTr("Allow for %1 min").arg(root.session.snooze)
                label: text
                onActivated: root.tell("snooze")
            }
            IconButton {
                visible: root.blocked
                icon: "close"
                label: qsTr("Back to the timer")
                onActivated: root.tell("dismiss")
            }
            IconButton {
                visible: !root.blocked
                icon: root.paused ? "play" : "pause"
                label: root.paused ? qsTr("Go on") : qsTr("Pause")
                onActivated: root.tell(root.paused ? "resume" : "pause")
            }
            IconButton {
                visible: !root.blocked && root.session.timed === true
                icon: "plus"
                label: qsTr("5 minutes more")
                onActivated: root.tell("more")
            }
            IconButton {
                visible: !root.blocked
                icon: "check"
                label: qsTr("Finish focus time")
                onActivated: root.tell("finish")
            }
        }
    }
}
