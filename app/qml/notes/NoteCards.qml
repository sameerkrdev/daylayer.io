// SPDX-License-Identifier: GPL-3.0-or-later
// The files that the page links to, each as a card with its picture, its name and what it is. A
// click opens it in its tool: a video project in the video editor, a picture in the image editor.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

ListView {
    id: root

    required property var files // Paths, all of this computer.
    // As one text, so that the cards are not made anew while someone types.
    readonly property string all: JSON.stringify(files)

    visible: count > 0
    height: 64
    orientation: ListView.Horizontal
    spacing: Tokens.padSmall
    clip: true
    model: JSON.parse(all).map(path => RecentThings.about(path)).filter(card => card.place !== undefined)
    Accessible.role: Accessible.List
    Accessible.name: qsTr("Files on the page")

    delegate: ThingCard {
        required property var modelData

        width: Math.min(280, fitting)
        thing: modelData
    }
}
