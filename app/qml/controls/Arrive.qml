// SPDX-License-Identifier: GPL-3.0-or-later
// How a menu, a dialog or a page comes: `target` fades in, while it grows from `from` or rises by
// `rise` pixels. Call restart() when it is shown. Nothing waits for it: it takes clicks and keys at
// once.
import QtQuick
import Daylayer

ParallelAnimation {
    id: arrive

    required property Item target
    property real from: 0.96
    property real rise: 0
    // Moves the picture only, whatever places the item.
    readonly property Translate shift: Translate {}

    Component.onCompleted: if (rise > 0)
        target.transform = [shift]

    NumberAnimation {
        target: arrive.target
        property: "opacity"
        from: 0
        to: 1
        duration: Tokens.quick
        easing.type: Easing.OutCubic
    }
    Glide {
        target: arrive.target
        property: "scale"
        from: arrive.from
        to: 1
    }
    Glide {
        target: arrive.shift
        property: "y"
        from: arrive.rise
        to: 0
    }
}
