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
    property color iconColor: primary ? Tokens.surface : Tokens.text
    property bool tipBelow: false
    signal activated

    width: Math.max(28, content.implicitWidth + 2 * Tokens.padSmall)
    height: 28
    radius: Tokens.radiusControl
    opacity: enabled ? 1 : 0.4
    color: primary ? Tokens.focus : (checked ? Tokens.elevated : (mouse.containsMouse || bordered ? Tokens.canvas : "transparent"))
    border.color: activeFocus || checked ? Tokens.focus : (bordered ? Tokens.border : "transparent")
    border.width: activeFocus ? Tokens.focusWidth : (checked || bordered ? 1 : 0)
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.checkable: !primary
    Accessible.checked: checked
    Accessible.onPressAction: activated()
    Keys.onSpacePressed: activated()

    Row {
        id: content

        anchors.centerIn: parent
        spacing: 4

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
            color: button.primary ? Tokens.surface : Tokens.text
            font.pointSize: Tokens.textHint
        }
    }
    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: button.activated()
    }
    Rectangle {
        visible: mouse.containsMouse && button.label !== "" && button.label !== button.text
        z: 10
        anchors.horizontalCenter: parent.horizontalCenter
        y: button.tipBelow ? parent.height + 6 : -height - 6
        width: tip.implicitWidth + 2 * Tokens.padSmall
        height: tip.implicitHeight + Tokens.padSmall
        radius: Tokens.radiusControl
        color: Tokens.text
        Accessible.ignored: true

        Text {
            id: tip

            anchors.centerIn: parent
            text: button.label
            color: Tokens.surface
            font.pointSize: Tokens.textHint
        }
    }
}
