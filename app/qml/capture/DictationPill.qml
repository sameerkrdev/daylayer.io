// SPDX-License-Identifier: GPL-3.0-or-later
// Dictation's pill, at the foot of the screen: how loud it is, and under the pointer, in the last
// minute or where no keys end it, also for how long it has listened and the buttons to finish and
// to cancel; then that it is written down, or what went wrong. Over that the last words so far. A window like RecordingBar's, in the
// same process. It never takes the keyboard from the app that gets the text.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property RecordingBackend backend
    readonly property bool problem: backend.problem !== ""
    readonly property int seconds: backend.options.seconds ?? 0
    readonly property int limit: 20 * 60 // As kLongest in app/dictation/dictation.cpp.
    readonly property bool open: hover.hovered || limit - seconds <= 60 || !backend.options.keys
    readonly property string words: problem ? "" : backend.options.text ?? ""
    readonly property rect area: Qt.rect(pill.x, pill.y, pill.width, pill.height)
    // The latest levels, the newest at the right.
    property var levels: Array(24).fill(0)

    function clock(seconds) {
        return Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0");
    }

    title: qsTr("Daylayer dictation")
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    onAreaChanged: backend.setInputAreas([area])
    onVisibleChanged: backend.setInputAreas([area])

    Connections {
        function onChanged() {
            if (root.backend.recording)
                root.levels = root.levels.slice(1).concat([root.backend.options.level ?? 0]);
        }

        target: root.backend
    }

    Pill {
        id: pill

        height: 34 + (live.visible ? live.height + Tokens.padMedium : 0)
        width: live.visible ? Math.min(460, root.width - 2 * Tokens.padLarge) : row.implicitWidth + 2 * (root.open ? Tokens.padSmall : Tokens.padMedium)
        radius: 17
        x: (root.width - width) / 2
        y: root.height - height - 3 * Tokens.padLarge

        HoverHandler {
            id: hover
        }
        // The last two lines; earlier ones move out at the top.
        Item {
            id: live

            visible: root.words !== ""
            x: Tokens.padMedium
            y: Tokens.padMedium
            width: parent.width - 2 * x
            height: Math.min(spoken.implicitHeight, 2 * metrics.height)
            clip: true

            FontMetrics {
                id: metrics

                font: spoken.font
            }
            Text {
                id: spoken

                anchors.bottom: parent.bottom
                width: parent.width
                text: root.words
                color: Tokens.text
                font.pointSize: Tokens.textBody
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }
        Row {
            id: row

            anchors.horizontalCenter: parent.horizontalCenter
            y: pill.height - 17 - height / 2
            spacing: Tokens.padSmall

            Icon {
                visible: root.problem
                anchors.verticalCenter: parent.verticalCenter
                name: "info"
                color: Tokens.error
            }
            Row {
                visible: root.backend.recording
                anchors.verticalCenter: parent.verticalCenter
                height: 20
                spacing: 2
                Accessible.role: Accessible.Graphic
                Accessible.name: qsTr("How loud the microphone hears you")

                Repeater {
                    model: root.levels.length

                    Rectangle {
                        required property int index

                        anchors.verticalCenter: parent.verticalCenter
                        width: 3
                        height: Math.max(3, 20 * root.levels[index])
                        radius: 1.5
                        color: root.levels[index] > 0.08 ? Tokens.text : Tokens.muted
                    }
                }
            }
            Text {
                visible: root.open || !root.backend.recording
                anchors.verticalCenter: parent.verticalCenter
                leftPadding: Tokens.space
                rightPadding: Tokens.space
                text: {
                    if (root.problem)
                        return root.backend.problem;
                    if (!root.backend.recording)
                        return qsTr("Writing it down…");
                    // The last minute counts down.
                    const left = root.limit - root.seconds;
                    return left <= 60 ? qsTr("%1 left").arg(root.clock(left)) : root.clock(root.seconds);
                }
                color: root.problem ? Tokens.error : Tokens.text
                font.pointSize: Tokens.textBody
                font.features: {
                    "tnum": 1
                }
                textFormat: Text.PlainText
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
            IconButton {
                visible: root.backend.recording && root.open
                anchors.verticalCenter: parent.verticalCenter
                height: 24
                radius: 12
                primary: true
                icon: "check"
                label: qsTr("Finish and write it down")
                onActivated: root.backend.stopRecording()
            }
            IconButton {
                visible: !root.problem && (root.open || !root.backend.recording)
                anchors.verticalCenter: parent.verticalCenter
                height: 24
                radius: 12
                icon: "close"
                label: qsTr("Cancel, and forget what was said")
                onActivated: root.backend.tellRecorder("cancel")
            }
        }
    }
}
