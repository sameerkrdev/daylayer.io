// SPDX-License-Identifier: GPL-3.0-or-later
// What the media app is making and has made, newest first, and where each file can go next.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: root

    required property MediaBackend backend
    readonly property int count: backend.jobs.length

    spacing: Tokens.padSmall
    visible: count > 0

    Item {
        width: parent.width
        height: 30

        SectionHeader {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Made here")
        }
        TextButton {
            anchors.right: parent.right
            text: qsTr("Clear the list")
            onClicked: root.backend.clearJobs()
        }
    }
    Repeater {
        model: root.count

        Rectangle {
            id: card

            required property int index
            readonly property var job: root.backend.jobs[index] ?? ({})
            readonly property bool going: job.state === "running" || job.state === "waiting"
            readonly property string kind: job.state === "done" ? root.backend.kindOf(job.path) : ""
            readonly property string says: {
                switch (job.state) {
                case "waiting":
                    return qsTr("Waiting");
                case "running":
                    return job.part >= 0 ? qsTr("%1 %").arg(Math.floor(job.part * 100)) : qsTr("Working");
                case "done":
                    return job.path;
                case "stopped":
                    return qsTr("Stopped");
                default:
                    return qsTr("Failed: %1").arg(job.note ?? "");
                }
            }

            width: root.width
            height: content.implicitHeight + 2 * Tokens.padMedium
            radius: Tokens.radiusCard
            color: Tokens.surface
            border.color: Tokens.border

            Column {
                id: content

                x: Tokens.padMedium
                y: Tokens.padMedium
                width: parent.width - 2 * x
                spacing: Tokens.padSmall

                Text {
                    width: parent.width
                    text: card.job.title ?? ""
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: Font.Medium
                }
                Text {
                    width: parent.width
                    text: card.says
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: card.job.state === "failed" ? Tokens.error : Tokens.muted
                    font.pointSize: Tokens.textHint
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }
                Rectangle {
                    visible: card.job.state === "running"
                    width: parent.width
                    height: 4
                    radius: 2
                    color: Tokens.fill

                    Rectangle {
                        width: parent.width * Math.max(0, card.job.part ?? 0)
                        height: parent.height
                        radius: 2
                        color: Tokens.accentFill
                    }
                }
                Flow {
                    width: parent.width
                    spacing: Tokens.space
                    visible: card.going || card.job.state === "done"

                    TextButton {
                        visible: card.going
                        icon: "stop"
                        text: qsTr("Stop")
                        onClicked: root.backend.stop(card.job.id)
                    }
                    TextButton {
                        visible: card.job.state === "done"
                        icon: "play"
                        text: qsTr("Open")
                        onClicked: root.backend.openFile(card.job.path)
                    }
                    TextButton {
                        visible: card.job.state === "done"
                        icon: "folder"
                        text: qsTr("Show in folder")
                        onClicked: root.backend.showInFolder(card.job.path)
                    }
                    TextButton {
                        visible: ["video", "image", "sound"].includes(card.kind)
                        icon: "film"
                        text: qsTr("Add to the video")
                        onClicked: root.backend.toEditor(card.job.path)
                    }
                    TextButton {
                        visible: card.kind === "image"
                        icon: "pen"
                        text: qsTr("Edit the picture")
                        onClicked: root.backend.editImage(card.job.path)
                    }
                    TextButton {
                        visible: card.kind !== ""
                        icon: "sliders"
                        text: qsTr("Use in a tool")
                        onClicked: root.backend.toTools(card.job.path)
                    }
                }
            }
        }
    }
}
