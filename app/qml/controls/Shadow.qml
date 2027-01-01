// SPDX-License-Identifier: GPL-3.0-or-later
// A soft shadow under its parent, for menus, dialogs and what is lifted. Drawn as rings that fade
// out, as rendering is in software (ADR 0006). The parent must not clip.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: shadow

    property int size: 18
    property int drop: 5 // So far below the parent.
    property real strength: Tokens.dark ? 0.16 : 0.055

    z: -1
    anchors.fill: parent

    Repeater {
        model: shadow.size + shadow.drop

        Rectangle {
            required property int index
            readonly property int out: index - shadow.drop // Beyond the parent's edge.

            anchors.fill: parent
            anchors.margins: -out
            anchors.topMargin: -out + shadow.drop
            anchors.bottomMargin: -out - shadow.drop
            radius: (shadow.parent as Rectangle)?.radius + out
            color: "transparent"
            border.color: Qt.rgba(0, 0, 0, shadow.strength * Math.pow(1 - Math.max(0, out) / shadow.size, 2))
            Accessible.ignored: true
        }
    }
}
