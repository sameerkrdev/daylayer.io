// SPDX-License-Identifier: GPL-3.0-or-later
// The palette's list of what can be done with the chosen result, as Raycast's action panel: the
// result's name on top, the main actions with their keys as caps, a line, then the rest, and a
// search line at the foot: typing narrows the list. The palette keeps the keyboard and hands the
// keys on to handleKey().
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Panel {
    id: root

    property var actions: []
    property int current: 0 // In `shown`.
    property string title // The result the actions are for.
    property string filter
    // The actions that fit the filter, each with its index in `actions`.
    readonly property var shown: actions.map((action, index) => Object.assign({
            index
        }, action)).filter(action => action.title.toLowerCase().includes(filter.toLowerCase()))
    signal chosen(int index)

    function open(list, name) {
        if (list.length === 0)
            return;
        actions = list;
        title = name ?? "";
        filter = "";
        current = 0;
        visible = true;
    }

    function handleKey(event) {
        const count = shown.length;
        if (event.key === Qt.Key_Escape && filter !== "")
            filter = "";
        else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Tab || (event.key === Qt.Key_K && event.modifiers & Qt.ControlModifier))
            visible = false;
        else if (event.key === Qt.Key_Up && count > 0)
            current = (current + count - 1) % count;
        else if (event.key === Qt.Key_Down && count > 0)
            current = (current + 1) % count;
        else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && count > 0)
            chosen(shown[current].index);
        else if (event.key === Qt.Key_Backspace)
            filter = filter.slice(0, -1);
        else if (event.text.length === 1 && event.text >= " " && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier)))
            filter += event.text;
        current = Math.min(current, Math.max(0, shown.length - 1));
        return true; // What is typed in the palette stays as it is while the list is open.
    }

    visible: false
    // Fades in, as Raycast's panel does; it goes at once.
    onVisibleChanged: if (visible)
        appear.restart()

    transformOrigin: Item.BottomRight

    ParallelAnimation {
        id: appear

        NumberAnimation {
            target: root
            property: "opacity"
            from: 0
            to: 1
            duration: 100
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: root
            property: "scale"
            from: 0.98
            to: 1
            duration: 100
            easing.type: Easing.OutCubic
        }
    }

    Column {
        width: 334

        Text {
            visible: root.title !== ""
            width: parent.width
            leftPadding: Tokens.padSmall
            topPadding: Tokens.space
            bottomPadding: Tokens.padSmall
            text: root.title
            elide: Text.ElideRight
            color: Tokens.muted
            font.pointSize: Tokens.textHint
            font.weight: Font.Medium
        }
        Repeater {
            model: root.shown

            // A line above the third action parts the main ones from the rest.
            Item {
                id: action

                required property int index
                required property var modelData

                readonly property bool parted: index > 0 && modelData.index === 2 && root.filter === ""

                width: parent.width
                height: parted ? 36 + 2 * Tokens.space + 1 : 36
                Accessible.role: Accessible.MenuItem
                Accessible.name: modelData.title
                Accessible.selected: index === root.current

                Rectangle {
                    visible: action.parted
                    y: Tokens.space
                    width: parent.width
                    height: 1
                    color: Tokens.border
                }
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 36
                    radius: Tokens.radiusControl
                    color: action.index === root.current ? Tokens.selected : "transparent"

                    Icon {
                        x: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        name: action.modelData.icon
                        color: action.modelData.confirm ? Tokens.error : (action.index === root.current ? Tokens.text : Tokens.muted)
                    }
                    Text {
                        x: 36
                        width: parent.width - x - (keys.visible ? keys.width : 0) - 2 * Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        text: action.modelData.title
                        color: action.modelData.confirm ? Tokens.error : Tokens.text
                        elide: Text.ElideRight
                        font.pointSize: Tokens.textBody
                    }
                    KeyCombo {
                        id: keys

                        anchors.right: parent.right
                        anchors.rightMargin: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        visible: action.modelData.index < 3
                        trigger: ["↵", "Ctrl+↵", "Alt+↵"][action.modelData.index] ?? ""
                        capHeight: 18
                    }
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onPositionChanged: root.current = action.index
                        onClicked: root.chosen(action.modelData.index)
                    }
                }
            }
        }
        Text {
            visible: root.shown.length === 0
            width: parent.width
            padding: Tokens.padSmall
            text: qsTr("No actions match")
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
        // The search line, as Raycast's "Search for actions…".
        Rectangle {
            width: parent.width
            height: 1
            color: Tokens.border
        }
        Text {
            width: parent.width
            leftPadding: Tokens.padSmall
            topPadding: Tokens.padSmall
            bottomPadding: Tokens.space
            text: root.filter !== "" ? root.filter : qsTr("Search for actions…")
            textFormat: Text.PlainText
            color: root.filter !== "" ? Tokens.text : Tokens.muted
            font.pointSize: Tokens.textBody
            Accessible.role: Accessible.EditableText
            Accessible.name: qsTr("Search for actions")
        }
    }
}
