// SPDX-License-Identifier: GPL-3.0-or-later
// A picture of a screen with windows on it, while a window command or a set of apps is made.
// `windows` is a list of {x, y, width, height, icon}, from 0 to 1; they move to a new place.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: picture

    property var windows: []
    property int chosen: 0
    property int screenWidth: 1920
    property int screenHeight: 1080
    property string name
    property string empty // Shown when there are no windows.
    signal picked(int index)

    spacing: Tokens.padSmall

    Rectangle {
        id: screen

        width: parent.width
        height: Math.min(360, width * picture.screenHeight / Math.max(1, picture.screenWidth))
        radius: Tokens.radiusCard
        border.color: Tokens.border
        clip: true
        gradient: Gradient {
            GradientStop {
                position: 0
                color: Qt.tint(Tokens.surface, Qt.alpha(Tokens.accentFill, 0.55))
            }
            GradientStop {
                position: 1
                color: Qt.tint(Tokens.canvas, Qt.alpha(Tokens.accentFill, 0.18))
            }
        }
        Accessible.role: Accessible.Graphic
        Accessible.name: qsTr("Where the windows go")

        Text {
            visible: picture.windows.length === 0
            anchors.centerIn: parent
            width: parent.width - 2 * Tokens.padLarge
            horizontalAlignment: Text.AlignHCenter
            text: picture.empty
            color: Tokens.muted
            wrapMode: Text.Wrap
            font.pointSize: Tokens.textBody
        }
        Repeater {
            // By number, so that a changed window moves instead of being made anew.
            model: picture.windows.length

            Rectangle {
                id: shownWindow

                required property int index
                readonly property var place: picture.windows[index] ?? ({})
                readonly property bool marked: index === picture.chosen

                x: 3 + (place.x ?? 0) * (screen.width - 6)
                y: 3 + (place.y ?? 0) * (screen.height - 6)
                z: marked ? 1 : 0
                width: Math.max(6, (place.width ?? 0) * (screen.width - 6))
                height: Math.max(6, (place.height ?? 0) * (screen.height - 6))
                radius: Tokens.radiusControl
                color: marked ? Qt.alpha(Tokens.accentFill, 0.6) : Qt.alpha("#FFFFFF", 0.28)
                border.width: marked ? 2 : 1
                border.color: Qt.alpha("#FFFFFF", 0.7)
                Behavior on x {
                    Slide {}
                }
                Behavior on y {
                    Slide {}
                }
                Behavior on width {
                    Slide {}
                }
                Behavior on height {
                    Slide {}
                }

                PaletteIcon {
                    visible: (shownWindow.place.icon ?? "") !== "" && parent.width > 40 && parent.height > 40
                    anchors.centerIn: parent
                    width: 32
                    height: 32
                    source: shownWindow.place.icon ? "app:" + shownWindow.place.icon : ""
                }
                TapHandler {
                    onTapped: picture.picked(shownWindow.index)
                }
            }
        }
    }

    component Slide: NumberAnimation {
        duration: 180
        easing.type: Easing.OutCubic
    }
    Text {
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        text: (picture.name !== "" ? picture.name + " · " : "") + picture.screenWidth + " × " + picture.screenHeight
        textFormat: Text.PlainText
        elide: Text.ElideRight
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }
}
