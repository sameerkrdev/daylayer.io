// SPDX-License-Identifier: GPL-3.0-or-later
// A thin line: across its parent, or `vertical` between toolbar groups.
import QtQuick
import Daylayer

Item {
    id: divider

    property bool vertical: false

    width: vertical ? 1 : (parent ? parent.width : 0)
    height: vertical ? Tokens.toolHeight : 1

    Rectangle {
        anchors.fill: parent
        anchors.topMargin: divider.vertical ? 4 : 0
        anchors.bottomMargin: anchors.topMargin
        color: Tokens.border
    }
}
