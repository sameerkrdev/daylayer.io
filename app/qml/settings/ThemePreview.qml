// SPDX-License-Identifier: GPL-3.0-or-later
// A palette drawn with `colors`, every colour of a theme (Tokens.withDefaults()): a list with a
// chosen row, tags, tiles, a switch and the foot with its button.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: preview

    required property var colors
    readonly property int row: Math.max(24, Math.min(38, Math.round(width / 13)))

    implicitWidth: 420
    implicitHeight: 420
    radius: Tokens.radiusCard
    color: colors.canvas
    border.color: colors.border
    clip: true
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("A palette in these colours")

    component Line: Text {
        required property color ink

        height: preview.row
        verticalAlignment: Text.AlignVCenter
        color: ink
        font.pixelSize: Math.round(preview.row * 0.42)
        elide: Text.ElideRight
    }
    component Hairline: Rectangle {
        width: parent?.width ?? 0
        height: 1
        color: preview.colors.border
    }

    Rectangle {
        id: palette

        anchors.fill: parent
        anchors.margins: Math.round(preview.row * 0.6)
        radius: Tokens.radiusTransient
        border.color: preview.colors.border
        gradient: Gradient {
            GradientStop {
                position: 0
                color: preview.colors.surface
            }
            GradientStop {
                position: 1
                color: preview.colors.surfaceEnd
            }
        }

        Column {
            width: parent.width
            height: parent.height - foot.height
            clip: true

            Line {
                x: preview.row * 0.6
                height: preview.row * 1.4
                ink: preview.colors.muted
                font.pixelSize: Math.round(preview.row * 0.5)
                text: qsTr("Search for apps and commands…")
            }
            Hairline {}
            Line {
                x: preview.row * 0.6
                ink: preview.colors.muted
                font.pixelSize: Math.round(preview.row * 0.34)
                text: qsTr("Results")
            }
            Repeater {
                model: [[qsTr("Theme studio"), qsTr("Command"), "accent"], [qsTr("Calendar"), qsTr("App"), "text"], [qsTr("Search files"), qsTr("Command"), "error"]]

                Rectangle {
                    id: line

                    required property int index
                    required property var modelData

                    x: preview.row * 0.25
                    width: parent.width - 2 * x
                    height: preview.row
                    radius: Tokens.radiusControl
                    color: index === 0 ? preview.colors.selected : index === 1 ? preview.colors.elevated : "transparent"

                    Rectangle {
                        id: dot

                        x: preview.row * 0.35
                        anchors.verticalCenter: parent.verticalCenter
                        width: preview.row * 0.55
                        height: width
                        radius: width * 0.28
                        color: preview.colors[line.modelData[2]]
                    }
                    Line {
                        anchors.left: dot.right
                        anchors.leftMargin: preview.row * 0.35
                        ink: preview.colors.text
                        text: line.modelData[0]
                    }
                    Line {
                        anchors.right: parent.right
                        anchors.rightMargin: preview.row * 0.35
                        ink: preview.colors.muted
                        text: line.modelData[1]
                    }
                }
            }
            Item {
                width: 1
                height: preview.row * 0.4
            }
            Row {
                x: preview.row * 0.6
                spacing: preview.row * 0.35

                Repeater {
                    model: [[qsTr("Accent"), "accent"], [qsTr("Error"), "error"], [qsTr("Quiet"), "muted"]]

                    Rectangle {
                        id: tag

                        required property var modelData

                        width: tagText.implicitWidth + preview.row * 0.6
                        height: preview.row * 0.75
                        radius: Tokens.radiusControl
                        color: "transparent"
                        border.color: preview.colors[tag.modelData[1]]

                        Line {
                            id: tagText

                            anchors.centerIn: parent
                            ink: preview.colors[tag.modelData[1]]
                            text: tag.modelData[0]
                        }
                    }
                }
                Rectangle {
                    width: preview.row * 1.4
                    height: preview.row * 0.75
                    radius: height / 2
                    color: preview.colors.fill

                    Rectangle {
                        x: 2
                        y: 2
                        width: parent.width / 2
                        height: parent.height - 4
                        radius: height / 2
                        color: preview.colors.chip
                    }
                }
            }
            Item {
                width: 1
                height: preview.row * 0.5
            }
            Row {
                x: preview.row * 0.6
                spacing: preview.row * 0.35

                Repeater {
                    model: ["accentFill", "side", "fill", "elevated"]

                    Rectangle {
                        required property string modelData

                        width: (palette.width - preview.row * 2.25) / 4
                        height: width * 0.7
                        radius: Tokens.radiusControl
                        color: preview.colors[modelData]
                        border.color: preview.colors.border
                    }
                }
            }
        }
        Item {
            id: foot

            anchors.bottom: parent.bottom
            width: parent.width
            height: preview.row * 1.4

            Hairline {}
            Line {
                x: preview.row * 0.6
                anchors.verticalCenter: parent.verticalCenter
                ink: preview.colors.muted
                text: qsTr("Theme studio")
            }
            Rectangle {
                anchors.right: parent.right
                anchors.rightMargin: preview.row * 0.3
                anchors.verticalCenter: parent.verticalCenter
                width: button.implicitWidth + preview.row * 0.8
                height: preview.row
                radius: Tokens.radiusControl
                color: preview.colors.accentFill

                Line {
                    id: button

                    anchors.centerIn: parent
                    ink: preview.colors.onAccent
                    text: qsTr("Open")
                }
            }
        }
    }
}
