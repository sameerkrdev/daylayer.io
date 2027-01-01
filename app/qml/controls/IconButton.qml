// SPDX-License-Identifier: GPL-3.0-or-later
// A compact button with an icon, optional short text or colour swatch, and a tooltip.
// Used by every toolbar (screenshot editor, drawing, recording) and by Stepper.
import QtQuick
import Daylayer

Rectangle {
    id: button

    property string icon
    // Accessible name and tooltip. The tooltip is hidden when it would repeat `text`.
    property string label
    property string text
    property string swatch // A colour shown as a dot, such as the current mark colour.
    property bool checked: false
    property bool primary: false
    property bool bordered: false
    property bool filledIcon: false
    property color iconColor: primary ? Tokens.onAccent : (checked ? Tokens.focus : Tokens.text)
    signal activated

    width: Math.max(Tokens.toolWidth, content.implicitWidth + 2 * (text === "" ? Tokens.padSmall : Tokens.padMedium))
    height: Tokens.toolHeight
    radius: Tokens.radiusControl
    opacity: enabled ? 1 : 0.4
    scale: mouse.pressed ? 0.94 : 1
    color: primary ? Tokens.accentFill : (checked ? Tokens.selected : (mouse.containsMouse ? Tokens.elevated : (bordered ? Tokens.canvas : Tokens.clear)))
    border.color: activeFocus ? (primary ? Tokens.text : Tokens.focus) : (bordered ? Tokens.border : "transparent")
    border.width: activeFocus ? Tokens.focusWidth : (bordered ? 1 : 0)
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.checkable: !primary
    Accessible.checked: checked
    Accessible.onPressAction: activated()
    Keys.onSpacePressed: activated()

    Behavior on color {
        Fade {}
    }
    Behavior on scale {
        Glide {}
    }

    Row {
        id: content

        anchors.centerIn: parent
        spacing: 6

        Rectangle {
            visible: button.swatch !== ""
            anchors.verticalCenter: parent.verticalCenter
            width: 16
            height: 16
            radius: 8
            color: button.swatch === "" ? "transparent" : button.swatch
            border.color: Tokens.border
        }
        Icon {
            visible: button.icon !== ""
            anchors.verticalCenter: parent.verticalCenter
            name: button.icon
            color: button.iconColor
            filled: button.filledIcon
        }
        Text {
            visible: button.text !== ""
            anchors.verticalCenter: parent.verticalCenter
            text: button.text
            textFormat: Text.PlainText
            color: button.primary ? Tokens.onAccent : Tokens.text
            font.pointSize: Tokens.textHint
            font.weight: button.primary || button.checked ? Font.DemiBold : Font.Normal
        }
    }
    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: button.activated()
        onContainsMouseChanged: if (!containsMouse)
            tooltip.shown = false
    }
    Timer {
        interval: 450 // Not for a pointer that only passes.
        running: mouse.containsMouse
        onTriggered: tooltip.shown = true
    }
    // The tooltip, above the button or, with no room there, below it. It belongs to the window so
    // that nothing in the toolbar covers it.
    Rectangle {
        id: tooltip

        property bool shown: false
        readonly property point over: visible ? button.mapToItem(null, button.width / 2, 0) : Qt.point(0, 0)
        readonly property point under: visible ? button.mapToItem(null, button.width / 2, button.height) : Qt.point(0, 0)

        parent: button.Window.window ? button.Window.window.contentItem : button
        visible: shown && mouse.containsMouse && button.label !== "" && button.label !== button.text
        z: 1000
        x: Math.max(4, Math.min((parent ? parent.width : 0) - width - 4, over.x - width / 2))
        y: over.y - height - 6 >= 4 ? over.y - height - 6 : under.y + 6
        width: tip.implicitWidth + 2 * Tokens.padSmall
        height: tip.implicitHeight + Tokens.padSmall
        radius: Tokens.radiusControl
        color: Tokens.text
        Accessible.ignored: true
        onVisibleChanged: if (visible)
            arrive.restart()

        Arrive {
            id: arrive

            target: tooltip
        }

        Text {
            id: tip

            anchors.centerIn: parent
            text: button.label
            textFormat: Text.PlainText
            color: Tokens.surface
            font.pointSize: Tokens.textHint
        }
    }
}
