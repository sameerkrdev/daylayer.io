// SPDX-License-Identifier: GPL-3.0-or-later
// A line icon in white on a rounded tile of colour, as macOS and Raycast mark each feature in
// their settings. The icon is decoration: the label next to it says what it is.
import QtQuick
import Daylayer

Rectangle {
    id: tile

    property string icon
    property color tint: "#8E8E93" // macOS grey, for the window's own pages.
    property int size: 22

    width: size
    height: size
    radius: Math.round(size * 0.26)
    color: tint
    Accessible.ignored: true

    Icon {
        anchors.centerIn: parent
        width: Math.round(tile.size * 0.7)
        height: width
        name: tile.icon
        color: "#FFFFFF"
    }
}
