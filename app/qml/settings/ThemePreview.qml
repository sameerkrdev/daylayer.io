// SPDX-License-Identifier: GPL-3.0-or-later
// A small palette drawn with `colors`, every colour of a theme (Tokens.withDefaults()).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: preview

    required property var colors
    readonly property int row: Math.round(height / 6)

    implicitWidth: 210
    implicitHeight: 132
    radius: Tokens.radiusControl
    color: colors.canvas
    border.color: colors.border
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("A palette in these colours")

    component Line: Text {
        required property color ink
        required property int row

        height: row
        verticalAlignment: Text.AlignVCenter
        color: ink
        font.pixelSize: Math.round(row * 0.5)
        font.weight: Font.Medium
        elide: Text.ElideRight
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: Math.round(preview.row * 0.4)
        radius: Tokens.radiusControl
        color: preview.colors.surface
        border.color: preview.colors.border

        Line {
            ink: preview.colors.muted
            row: preview.row
            x: preview.row * 0.5
            text: qsTr("Search")
        }
        Rectangle {
            y: preview.row
            width: parent.width
            height: 1
            color: preview.colors.border
        }
        Rectangle {
            x: preview.row * 0.25
            y: preview.row * 1.2
            width: parent.width - 2 * x
            height: preview.row
            radius: 5
            color: preview.colors.selected

            Line {
                ink: preview.colors.text
                row: preview.row
                x: preview.row * 0.4
                text: qsTr("Chosen row")
            }
            Line {
                ink: preview.colors.muted
                row: preview.row
                anchors.right: parent.right
                anchors.rightMargin: preview.row * 0.4
                text: qsTr("App")
            }
        }
        Line {
            ink: preview.colors.text
            row: preview.row
            x: preview.row * 0.65
            y: preview.row * 2.2
            text: qsTr("Another row")
        }
        Row {
            x: preview.row * 0.5
            y: preview.row * 3.5
            spacing: preview.row * 0.35

            Rectangle {
                width: button.implicitWidth + preview.row
                height: preview.row
                radius: height / 2
                color: preview.colors.accentFill

                Line {
                    id: button

                    ink: preview.colors.onAccent
                    row: preview.row
                    anchors.centerIn: parent
                    text: qsTr("Button")
                }
            }
            Rectangle {
                width: preview.row * 1.8
                height: preview.row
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
            Line {
                ink: preview.colors.accent
                row: preview.row
                text: qsTr("Accent")
            }
            Line {
                ink: preview.colors.error
                row: preview.row
                text: qsTr("Error")
            }
        }
    }
}
