// SPDX-License-Identifier: GPL-3.0-or-later
// An on/off switch with an On/Off label. Space toggles it when focused.
import QtQuick
import Daylayer

Row {
    id: toggle

    property bool checked: false
    property string label // Accessible name.
    signal toggled(bool value)

    function flip() {
        if (toggle.enabled)
            toggle.toggled(!toggle.checked);
    }

    spacing: Tokens.padSmall
    opacity: enabled ? 1 : 0.45
    activeFocusOnTab: true
    Accessible.role: Accessible.CheckBox
    Accessible.name: label
    Accessible.checkable: true
    Accessible.checked: checked
    Accessible.onToggleAction: flip()
    Accessible.onPressAction: flip()
    Keys.onSpacePressed: flip()

    Text {
        anchors.verticalCenter: parent.verticalCenter
        text: toggle.checked ? qsTr("On") : qsTr("Off")
        color: Tokens.text
        font.pointSize: Tokens.textHint
    }
    Rectangle {
        width: 40
        height: 22
        radius: 11
        color: toggle.checked ? Tokens.focus : "transparent"
        border.color: toggle.activeFocus || toggle.checked ? Tokens.focus : Tokens.muted
        border.width: toggle.activeFocus ? Tokens.focusWidth : 1

        Rectangle {
            x: toggle.checked ? parent.width - width - 4 : 4
            anchors.verticalCenter: parent.verticalCenter
            width: 14
            height: 14
            radius: 7
            color: toggle.checked ? Tokens.surface : Tokens.muted

            Behavior on x {
                NumberAnimation {
                    duration: 120
                }
            }
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: toggle.flip()
        }
    }
}
