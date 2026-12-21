// SPDX-License-Identifier: GPL-3.0-or-later
// The emoji and clipboard picker (see picker.h), as Windows' Win+. and Win+V: two tabs, a search
// field that keeps the keyboard, then an emoji grid with its groups, or the clipboard history as
// cards. Arrows choose, Enter picks, Tab changes the tab, Escape closes.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property PickerBackend backend
    property string tab: "emoji" // Or "clipboard".
    property int group: 0
    readonly property bool emojiTab: tab === "emoji"
    readonly property var emoji: backend.findEmoji(search.text, group)
    readonly property var clips: {
        backend.revision; // Read again when the history changed.
        return backend.findClips(search.text);
    }
    readonly property var currentEmoji: emoji[grid.currentIndex] ?? null
    readonly property var currentClip: clips[list.currentIndex] ?? null

    function pickCurrent() {
        if (emojiTab && currentEmoji)
            backend.pick(currentEmoji.text);
        else if (!emojiTab && currentClip)
            backend.pickClip(currentClip.key);
    }

    function move(key) {
        if (emojiTab) {
            if (key === Qt.Key_Up)
                grid.moveCurrentIndexUp();
            else if (key === Qt.Key_Down)
                grid.moveCurrentIndexDown();
            else if (key === Qt.Key_Left)
                grid.moveCurrentIndexLeft();
            else
                grid.moveCurrentIndexRight();
        } else if (key === Qt.Key_Up) {
            list.decrementCurrentIndex();
        } else if (key === Qt.Key_Down) {
            list.incrementCurrentIndex();
        } else {
            return false; // Left and Right move in the search text.
        }
        return true;
    }

    function handleKey(event) {
        switch (event.key) {
        case Qt.Key_Escape:
            root.hide();
            return true;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            root.pickCurrent();
            return true;
        case Qt.Key_Tab:
        case Qt.Key_Backtab:
            root.tab = root.emojiTab ? "clipboard" : "emoji";
            return true;
        case Qt.Key_Up:
        case Qt.Key_Down:
        case Qt.Key_Left:
        case Qt.Key_Right:
            return root.move(event.key);
        case Qt.Key_Delete:
            // At the end of the search text, Delete removes the chosen clip.
            if (root.emojiTab || !root.currentClip || search.cursorPosition < search.text.length)
                return false;
            root.backend.remove(root.currentClip.key);
            return true;
        case Qt.Key_P:
            if (root.emojiTab || !root.currentClip || !(event.modifiers & Qt.ControlModifier))
                return false;
            root.backend.pin(root.currentClip.key, !root.currentClip.pinned);
            return true;
        }
        return false;
    }

    title: emojiTab ? qsTr("Emoji") : qsTr("Clipboard")
    width: 400
    height: 460
    flags: Qt.FramelessWindowHint
    color: "transparent"
    visible: false

    onVisibleChanged: {
        if (!visible)
            return;
        search.clear();
        group = 0;
        grid.currentIndex = 0;
        list.currentIndex = 0;
        grid.positionViewAtBeginning();
        list.positionViewAtBeginning();
        search.forceActiveFocus();
    }
    onActiveChanged: {
        if (!active && visible)
            root.hide();
    }
    onTabChanged: {
        search.clear();
        search.forceActiveFocus();
    }
    onEmojiChanged: grid.currentIndex = 0
    onGroupChanged: grid.positionViewAtBeginning()

    Rectangle {
        anchors.fill: parent
        radius: Tokens.radiusTransient
        color: Tokens.surface
        border.color: Tokens.border
    }

    Segmented {
        id: tabs

        x: Tokens.padMedium
        y: Tokens.padMedium
        options: [
            {
                value: "emoji",
                label: qsTr("Emoji")
            },
            {
                value: "clipboard",
                label: qsTr("Clipboard")
            }
        ]
        current: root.tab
        onChosen: value => root.tab = value
    }

    // Search field; it keeps the keyboard throughout.
    Rectangle {
        id: searchBox

        anchors.top: tabs.bottom
        anchors.topMargin: Tokens.padSmall
        x: Tokens.padMedium
        width: parent.width - 2 * Tokens.padMedium
        height: 36
        radius: Tokens.radiusControl
        color: Tokens.canvas
        border.color: search.activeFocus ? Tokens.focus : Tokens.border
        border.width: search.activeFocus ? Tokens.focusWidth : 1

        TextInput {
            id: search

            anchors.fill: parent
            anchors.leftMargin: Tokens.padMedium
            anchors.rightMargin: Tokens.padMedium
            color: Tokens.text
            selectionColor: Tokens.focus
            selectedTextColor: Tokens.surface
            font.pointSize: Tokens.textBody
            verticalAlignment: TextInput.AlignVCenter
            clip: true
            Accessible.role: Accessible.EditableText
            Accessible.name: root.emojiTab ? qsTr("Search emoji") : qsTr("Search the clipboard history")
            Accessible.description: qsTr("Arrows choose, Enter picks, Tab changes between emoji and clipboard, Escape closes.")
            onTextChanged: list.currentIndex = 0
            Keys.onPressed: event => {
                event.accepted = root.handleKey(event);
            }

            Text {
                anchors.fill: parent
                verticalAlignment: Text.AlignVCenter
                visible: search.text.length === 0
                text: search.Accessible.name
                color: Tokens.muted
                font: search.font
                elide: Text.ElideRight
                Accessible.ignored: true
            }
        }
    }

    // Emoji: the groups, then the grid.
    Row {
        id: groups

        visible: root.emojiTab && search.text === ""
        anchors.top: searchBox.bottom
        anchors.topMargin: Tokens.padSmall
        x: Tokens.padMedium
        spacing: 2

        Repeater {
            model: root.backend.groups

            IconButton {
                required property var modelData
                required property int index

                width: (root.width - 2 * Tokens.padMedium) / root.backend.groups.length - 2
                text: modelData.icon
                label: modelData.name
                checked: root.group === index
                activeFocusOnTab: false
                onActivated: {
                    root.group = index;
                    search.forceActiveFocus();
                }
            }
        }
    }
    GridView {
        id: grid

        visible: root.emojiTab
        anchors.top: groups.visible ? groups.bottom : searchBox.bottom
        anchors.topMargin: Tokens.padSmall
        anchors.bottom: footer.top
        x: Tokens.padSmall
        width: parent.width - 2 * Tokens.padSmall
        clip: true
        model: root.emoji
        cellWidth: Math.floor(width / 8)
        cellHeight: cellWidth
        highlightMoveDuration: 0
        boundsBehavior: Flickable.StopAtBounds
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Emoji")

        delegate: Rectangle {
            id: cell

            required property var modelData
            required property int index

            width: GridView.view.cellWidth
            height: GridView.view.cellHeight
            radius: Tokens.radiusControl
            color: GridView.isCurrentItem ? Tokens.selected : "transparent"
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.name
            Accessible.selected: GridView.isCurrentItem

            Text {
                anchors.centerIn: parent
                text: cell.modelData.text
                font.pixelSize: cell.height * 0.6
                Accessible.ignored: true
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onPositionChanged: grid.currentIndex = cell.index
                onClicked: root.backend.pick(cell.modelData.text)
            }
        }
    }

    // Clipboard: what to do with the whole history, then the clips.
    Row {
        id: clipTools

        visible: !root.emojiTab && root.backend.historyOn
        anchors.top: searchBox.bottom
        anchors.topMargin: Tokens.padSmall
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padMedium
        spacing: Tokens.space

        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: root.backend.paused
            text: qsTr("Paused: nothing new is kept")
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        IconButton {
            icon: root.backend.paused ? "play" : "pause"
            label: root.backend.paused ? qsTr("Go on with the history") : qsTr("Pause the history")
            activeFocusOnTab: false
            onActivated: root.backend.setPaused(!root.backend.paused)
        }
        IconButton {
            icon: "trash"
            text: qsTr("Clear all")
            label: qsTr("Clear all, but the pinned clips")
            activeFocusOnTab: false
            onActivated: root.backend.clear()
        }
    }
    ListView {
        id: list

        visible: !root.emojiTab && root.backend.historyOn
        anchors.top: clipTools.bottom
        anchors.topMargin: Tokens.padSmall
        anchors.bottom: footer.top
        x: Tokens.padMedium
        width: parent.width - 2 * Tokens.padMedium
        clip: true
        spacing: Tokens.padSmall
        model: root.clips
        highlightMoveDuration: 0
        boundsBehavior: Flickable.StopAtBounds
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Clipboard history")

        delegate: Rectangle {
            id: card

            required property var modelData
            required property int index
            readonly property bool picture: modelData.image !== ""

            width: ListView.view.width
            height: Math.max(content.height, buttons.height) + 2 * Tokens.padMedium
            radius: Tokens.radiusCard
            color: ListView.isCurrentItem ? Tokens.selected : Tokens.canvas
            border.color: Tokens.border
            Accessible.role: Accessible.ListItem
            Accessible.name: picture ? qsTr("Picture") : modelData.text
            Accessible.selected: ListView.isCurrentItem

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onPositionChanged: list.currentIndex = card.index
                onClicked: root.backend.pickClip(card.modelData.key)
            }
            Item {
                id: content

                x: Tokens.padMedium
                y: Tokens.padMedium
                width: buttons.x - x - Tokens.padSmall
                height: card.picture ? 96 : clipText.height

                Text {
                    id: clipText

                    visible: !card.picture
                    width: parent.width
                    text: card.modelData.text
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                Image {
                    visible: card.picture
                    anchors.fill: parent
                    source: card.modelData.image
                    sourceSize: Qt.size(width * 2, height * 2)
                    fillMode: Image.PreserveAspectFit
                    horizontalAlignment: Image.AlignLeft
                    asynchronous: true
                    Accessible.ignored: true
                }
            }
            Column {
                id: buttons

                x: card.width - width - Tokens.padSmall
                y: Tokens.padSmall
                spacing: 2

                IconButton {
                    icon: "star"
                    filledIcon: card.modelData.pinned
                    checked: card.modelData.pinned
                    label: card.modelData.pinned ? qsTr("Unpin (Ctrl+P)") : qsTr("Pin, to keep it (Ctrl+P)")
                    activeFocusOnTab: false
                    onActivated: root.backend.pin(card.modelData.key, !card.modelData.pinned)
                }
                IconButton {
                    icon: "trash"
                    label: qsTr("Remove (Delete)")
                    activeFocusOnTab: false
                    onActivated: root.backend.remove(card.modelData.key)
                }
            }
        }
    }
    Column {
        visible: !root.emojiTab && (!root.backend.historyOn || list.count === 0)
        anchors.centerIn: parent
        width: parent.width - 4 * Tokens.padLarge
        spacing: Tokens.padMedium

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: !root.backend.historyOn ? qsTr("The clipboard history is off.") : (search.text === "" ? qsTr("Nothing copied yet. Copy some text or a picture, and it shows up here.") : qsTr("Nothing found"))
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
        TextButton {
            visible: !root.backend.historyOn
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Turn it on")
            onClicked: root.backend.openSettings()
        }
    }
    Text {
        visible: root.emojiTab && grid.count === 0
        anchors.centerIn: grid
        text: qsTr("Nothing found")
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }

    // What the keys do, and the chosen emoji's name.
    Item {
        id: footer

        anchors.bottom: parent.bottom
        width: parent.width
        height: 36

        Text {
            x: Tokens.padMedium
            width: parent.width - 2 * Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            text: {
                const keys = root.backend.canType ? qsTr("Enter types it in") : qsTr("Enter copies; paste with Ctrl+V");
                return root.emojiTab && root.currentEmoji ? root.currentEmoji.text + "  " + root.currentEmoji.name + "  ·  " + keys : keys;
            }
            color: Tokens.muted
            font.pointSize: Tokens.textHint
            elide: Text.ElideRight
        }
    }
}
