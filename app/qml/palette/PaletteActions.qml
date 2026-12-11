// SPDX-License-Identifier: GPL-3.0-or-later
// The palette's list of what can be done with the chosen result. The palette keeps the keyboard
// and hands the keys on to handleKey().
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Panel {
    id: root

    property var actions: []
    property int current: 0
    signal chosen(int index)

    function open(list) {
        if (list.length === 0)
            return;
        actions = list;
        current = 0;
        visible = true;
    }

    function handleKey(event) {
        if (event.key === Qt.Key_Escape || event.key === Qt.Key_Tab || (event.key === Qt.Key_K && event.modifiers & Qt.ControlModifier))
            visible = false;
        else if (event.key === Qt.Key_Up)
            current = (current + actions.length - 1) % actions.length;
        else if (event.key === Qt.Key_Down)
            current = (current + 1) % actions.length;
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
            chosen(current);
        return true; // What is typed stays as it is while the list is open.
    }

    visible: false

    Column {
        width: 340

        Repeater {
            model: root.actions

            Rectangle {
                id: action

                required property int index
                required property var modelData

                width: parent.width
                height: 36
                radius: Tokens.radiusControl
                color: index === root.current ? Tokens.canvas : "transparent"
                border.color: Tokens.focus
                border.width: index === root.current ? Tokens.focusWidth : 0
                Accessible.role: Accessible.MenuItem
                Accessible.name: modelData.title
                Accessible.selected: index === root.current

                Icon {
                    x: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    name: action.modelData.icon
                    color: action.modelData.confirm ? Tokens.error : Tokens.muted
                }
                Text {
                    x: 36
                    width: parent.width - x - keys.width - 2 * Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    text: action.modelData.title
                    color: action.modelData.confirm ? Tokens.error : Tokens.text
                    elide: Text.ElideRight
                    font.pointSize: Tokens.textBody
                }
                Text {
                    id: keys

                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    text: action.index === 0 ? qsTr("Enter") : (action.index === 1 ? qsTr("Ctrl+Enter") : "")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onPositionChanged: root.current = action.index
                    onClicked: root.chosen(action.index)
                }
            }
        }
    }
}
