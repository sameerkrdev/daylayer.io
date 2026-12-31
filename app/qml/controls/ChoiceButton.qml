// SPDX-License-Identifier: GPL-3.0-or-later
// One choice out of a grid of some, for lists too long for Segmented.
import QtQuick
import Daylayer

Rectangle {
    id: choice

    property string text
    property bool checked: false
    signal chosen

    height: 34
    radius: Tokens.radiusControl
    color: checked ? Qt.tint(Tokens.surface, Qt.alpha(Tokens.accentFill, 0.08)) : (choiceMouse.containsMouse ? Tokens.elevated : Tokens.surface)
    border.color: checked ? Tokens.accentFill : (activeFocus ? Tokens.focus : Tokens.border)
    border.width: activeFocus ? Tokens.focusWidth : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.RadioButton
    Accessible.name: text
    Accessible.checked: checked
    Accessible.onPressAction: chosen()
    Keys.onSpacePressed: chosen()
    Keys.onReturnPressed: chosen()

    Text {
        anchors.centerIn: parent
        width: parent.width - 6
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        text: choice.text
        textFormat: Text.PlainText
        color: Tokens.text
        font.pointSize: Tokens.textHint
        font.weight: choice.checked ? Font.DemiBold : Font.Normal
    }
    MouseArea {
        id: choiceMouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: choice.chosen()
    }
}
