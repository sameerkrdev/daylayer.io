// SPDX-License-Identifier: GPL-3.0-or-later
// The soft ring around a text box that has the keyboard, as macOS draws it. It lies outside its
// parent.
import QtQuick
import Daylayer

Rectangle {
    property bool shown: false

    z: -1
    anchors.fill: parent
    anchors.margins: shown ? -3 : -8
    radius: (parent as Rectangle)?.radius - anchors.margins
    color: "transparent"
    border.color: Qt.alpha(Tokens.focus, 0.35)
    border.width: 3
    opacity: shown ? 1 : 0
    Accessible.ignored: true

    Behavior on opacity {
        Glide {}
    }
    Behavior on anchors.margins {
        Glide {}
    }
}
