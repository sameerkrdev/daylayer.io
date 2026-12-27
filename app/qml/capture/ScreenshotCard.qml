// SPDX-License-Identifier: GPL-3.0-or-later
// The card after a screenshot that was saved (CAP-045): the picture in a corner of the screen, with
// what is done with it most. It goes by itself unless the pointer is on it.
//
// Its own window, in the recording toolbar's process (ADR 0008).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property RecordingBackend backend
    readonly property var shot: backend.options
    property bool copied: false

    function tell(what: string): void {
        backend.tellRecorder("shot " + what);
    }

    title: qsTr("Daylayer screenshot")
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    width: card.width
    height: card.height
    onShotChanged: {
        copied = false;
        ends.restart();
    }

    Timer {
        id: ends

        interval: root.copied ? 1500 : 6000
        running: !over.hovered
        onTriggered: root.tell("close")
    }

    Panel {
        id: card

        HoverHandler {
            id: over
        }
        Column {
            spacing: Tokens.padSmall

            Rectangle {
                width: 264
                height: 160
                radius: Tokens.radiusControl
                color: Tokens.canvas

                Image {
                    anchors.fill: parent
                    anchors.margins: 4
                    source: root.shot.url ?? ""
                    sourceSize: Qt.size(2 * width, 2 * height)
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    cache: false
                    Accessible.role: Accessible.Graphic
                    Accessible.name: qsTr("The screenshot, saved")
                }
                TapHandler {
                    onTapped: root.tell("edit")
                }
            }
            Row {
                spacing: 2

                IconButton {
                    icon: root.copied ? "check" : "clipboard"
                    text: root.copied ? qsTr("Copied") : qsTr("Copy")
                    label: text
                    onActivated: {
                        root.copied = root.backend.copyPicture(root.shot.path);
                        ends.restart();
                    }
                }
                IconButton {
                    icon: "pen"
                    text: qsTr("Edit")
                    label: text
                    onActivated: root.tell("edit")
                }
                IconButton {
                    icon: "folder"
                    label: qsTr("Show in folder")
                    onActivated: root.tell("folder")
                }
                IconButton {
                    icon: "trash"
                    label: qsTr("Move to the trash")
                    onActivated: root.tell("delete")
                }
                IconButton {
                    icon: "close"
                    label: qsTr("Close")
                    onActivated: root.tell("close")
                }
            }
        }
    }
}
