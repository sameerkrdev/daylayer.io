// SPDX-License-Identifier: GPL-3.0-or-later
// The floating capsule at the foot of the palette and the picker, with a soft edge.
import QtQuick
import Daylayer

Rectangle {
    height: 36
    radius: height / 2
    color: Tokens.surface
    border.color: Tokens.border

    // A soft edge under it.
    Rectangle {
        z: -1
        x: 0
        y: 1
        width: parent.width
        height: parent.height
        radius: parent.radius
        color: Tokens.shadow
        opacity: 0.5
    }
}
