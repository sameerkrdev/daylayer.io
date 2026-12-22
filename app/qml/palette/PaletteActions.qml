// SPDX-License-Identifier: GPL-3.0-or-later
// The palette's list of what can be done with the chosen result, as Raycast's action panel: the
// result's name on top, the main actions with their keys as caps, a line, then the rest, and a
// search line at the foot: typing narrows the list. An action with others under it (CMD-151) opens
// them in its place: Right or Enter goes in, Left or Escape back. The palette keeps the keyboard and hands the
// keys on to handleKey(). The notes window uses it too, with a line of `details` under some titles.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Panel {
    id: root

    property var actions: []
    property int current: 0 // In `shown`.
    property string title // The result the actions are for.
    property string filter
    property bool searchable: true // Shows the line with the filter.
    property bool ownKeys: false // Shows only the keys the actions bring, not Enter for the first.
    property real mostHeight: 400 // The room there is for the panel.
    property bool nested: false // These are under another action: Left and Escape go back.
    property var listKeys: ({}) // With Ctrl; see Palette.qml.
    // The actions that fit the filter, each with its index in `actions`.
    readonly property var shown: actions.map((action, index) => Object.assign({
            index
        }, action)).filter(action => action.title.toLowerCase().includes(filter.toLowerCase()))
    signal chosen(int index)
    // The keys of one of the actions.
    signal keysPressed(string keys)
    signal wentBack

    function open(list, name, under) {
        if (list.length === 0)
            return;
        nested = under === true;
        actions = list;
        title = name ?? "";
        filter = "";
        current = 0;
        visible = true;
    }

    function handleKey(event, keys) {
        const count = shown.length;
        const control = event.modifiers & Qt.ControlModifier && !(event.modifiers & Qt.ShiftModifier);
        const step = control ? listKeys[event.key] : 0;
        if (keys && actions.some(action => action.keys === keys)) {
            keysPressed(keys);
            return true;
        }
        if (event.key === Qt.Key_Escape && filter !== "")
            filter = "";
        else if (nested && (event.key === Qt.Key_Escape || event.key === Qt.Key_Left || (event.key === Qt.Key_Backspace && filter === "")))
            wentBack();
        else if (event.key === Qt.Key_Right && shown[current]?.more)
            chosen(shown[current].index);
        else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Tab || (event.key === Qt.Key_K && event.modifiers & Qt.ControlModifier && !step))
            visible = false;
        else if ((event.key === Qt.Key_Up || step === Qt.Key_Up) && count > 0)
            current = (current + count - 1) % count;
        else if ((event.key === Qt.Key_Down || step === Qt.Key_Down) && count > 0)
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
            text: (root.nested ? "‹  " : "") + root.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Tokens.muted
            font.pointSize: Tokens.textHint
            font.weight: Font.Medium
            Accessible.role: root.nested ? Accessible.Button : Accessible.StaticText
            Accessible.name: root.nested ? qsTr("Back from %1").arg(root.title) : root.title
            Accessible.onPressAction: if (root.nested)
                root.wentBack()

            MouseArea {
                anchors.fill: parent
                enabled: root.nested
                cursorShape: Qt.PointingHandCursor
                onClicked: root.wentBack()
            }
        }
        ListView {
            width: parent.width
            // Scrolls when the palette is too low for all of them.
            height: Math.min(contentHeight, root.mostHeight - (root.searchable ? 90 : 0))
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            highlightFollowsCurrentItem: false
            currentIndex: root.current
            onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
            model: root.shown

            // A line above the third action parts the main ones from the rest; the palette's own
            // actions follow under headings.
            delegate: Item {
                id: action

                required property int index
                required property var modelData

                readonly property bool parted: index > 0 && modelData.index === 2 && root.searchable && root.filter === "" && !headed
                readonly property bool headed: root.filter === "" && (modelData.section ?? "") !== "" && modelData.section !== root.shown[index - 1]?.section

                width: ListView.view.width
                readonly property int rowHeight: modelData.details ? 46 : 36

                height: rowHeight + (headed ? 26 : (parted ? 2 * Tokens.space + 1 : 0))
                Accessible.role: Accessible.MenuItem
                Accessible.name: modelData.title
                Accessible.description: modelData.more ? qsTr("Opens more actions") : (modelData.details ?? "")
                Accessible.selected: index === root.current

                Text {
                    visible: action.headed
                    x: Tokens.padSmall
                    width: parent.width - 2 * x
                    height: 26
                    verticalAlignment: Text.AlignBottom
                    bottomPadding: 3
                    text: action.headed ? action.modelData.section : ""
                    textFormat: Text.PlainText
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                    font.weight: Font.Medium
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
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
                    height: action.rowHeight
                    radius: Tokens.radiusControl
                    color: action.index === root.current ? Tokens.selected : "transparent"

                    Icon {
                        x: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        name: action.modelData.icon
                        color: action.modelData.confirm ? Tokens.error : (action.index === root.current ? Tokens.text : Tokens.muted)
                    }
                    Column {
                        x: 36
                        width: parent.width - x - (keys.visible ? keys.width : 0) - (opens.visible ? opens.width : 0) - 2 * Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter

                        Text {
                            width: parent.width
                            text: action.modelData.title
                            textFormat: Text.PlainText
                            color: action.modelData.confirm ? Tokens.error : Tokens.text
                            elide: Text.ElideRight
                            font.pointSize: Tokens.textBody
                        }
                        Text {
                            visible: text !== ""
                            width: parent.width
                            text: action.modelData.details ?? ""
                            textFormat: Text.PlainText
                            color: Tokens.muted
                            elide: Text.ElideRight
                            font.pointSize: Tokens.textHint
                        }
                    }
                    KeyCombo {
                        id: keys

                        anchors.right: parent.right
                        anchors.rightMargin: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        visible: trigger !== "" && !opens.visible
                        trigger: (root.ownKeys ? null : ["↵", "Ctrl+↵", "Alt+↵"][action.modelData.index]) ?? action.modelData.keys ?? ""
                        capHeight: 18
                    }
                    Text {
                        id: opens

                        anchors.right: parent.right
                        anchors.rightMargin: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        visible: action.modelData.more ?? false
                        text: "›"
                        color: Tokens.muted
                        font.pointSize: Tokens.textBody * 1.3
                        Accessible.ignored: true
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
            visible: root.searchable
            width: parent.width
            height: 1
            color: Tokens.border
        }
        Text {
            visible: root.searchable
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
