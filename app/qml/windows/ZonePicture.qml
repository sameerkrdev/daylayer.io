// SPDX-License-Identifier: GPL-3.0-or-later
// A small picture of a layout, or of where a workspace's windows go. `zones` is a list of
// {x, y, width, height} from 0 to 1; `chosen` marks one of them. With `icons`, one per zone, it
// shows whose place each is.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: picture

    property var zones: []
    property var icons: []
    property int chosen: -1
    property bool framed: false
    property string label // Accessible name.
    readonly property real inset: width > 60 ? 5 : 2

    implicitWidth: 120
    implicitHeight: 68
    radius: width > 60 ? Tokens.radiusControl : 4
    color: Tokens.canvas
    border.width: framed ? 2 : 1
    border.color: framed ? Tokens.focus : Tokens.border
    Accessible.role: Accessible.Graphic
    Accessible.name: label

    Repeater {
        model: picture.zones

        Rectangle {
            id: zone

            required property var modelData
            required property int index
            readonly property real gap: picture.width > 60 ? 3 : 1

            x: picture.inset + modelData.x * (picture.width - 2 * picture.inset)
            y: picture.inset + modelData.y * (picture.height - 2 * picture.inset)
            width: Math.max(2, modelData.width * (picture.width - 2 * picture.inset) - gap)
            height: Math.max(2, modelData.height * (picture.height - 2 * picture.inset) - gap)
            radius: picture.width > 60 ? 4 : 2
            color: index === picture.chosen ? Tokens.accentFill : Tokens.selected

            Image {
                readonly property string name: picture.icons[zone.index] ?? ""

                visible: name !== "" && zone.width > 18 && zone.height > 18
                anchors.centerIn: parent
                width: 16
                height: 16
                sourceSize: Qt.size(32, 32)
                source: visible ? "image://app-icon/" + encodeURI(name).replace(/#/g, "%23") : ""
            }
        }
    }
}
