// SPDX-License-Identifier: GPL-3.0-or-later
// A bordered group of settings. With `clickable` the whole card acts as a button.
import QtQuick
import Daylayer

Rectangle {
    id: card

    default property alias content: inner.data
    property bool clickable: false
    signal clicked

    height: inner.childrenRect.height + 2 * Tokens.padLarge
    radius: Tokens.radiusControl
    color: clickable && cardMouse.containsMouse ? Tokens.elevated : Tokens.surface
    border.color: Tokens.border
    Accessible.role: clickable ? Accessible.Button : Accessible.Grouping
    Accessible.onPressAction: if (clickable)
        clicked()

    MouseArea {
        id: cardMouse

        anchors.fill: parent
        enabled: card.clickable
        hoverEnabled: true
        cursorShape: card.clickable ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: card.clicked()
    }
    Item {
        id: inner

        x: Tokens.padLarge
        y: Tokens.padLarge
        width: card.width - 2 * Tokens.padLarge
        height: childrenRect.height
    }
}
