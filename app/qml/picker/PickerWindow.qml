// SPDX-License-Identifier: GPL-3.0-or-later
// The emoji, clipboard and snippet picker (see picker.h), as Windows' Win+. and Win+V: three tabs,
// a search field that keeps the keyboard, then an emoji grid with its groups and skin tones, the
// clipboard history as cards with a filter by kind, or the snippets. Arrows choose, Enter picks,
// Tab changes the tab, Escape closes.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property PickerBackend backend
    property string tab: "emoji" // Or "clipboard", "snippets".
    property int group: 0
    property string clipKind: "" // "text", "link", "colour", "picture"; empty for all.
    property var asking: null // The snippet whose {argument} is being typed.
    property bool choosingTone: false
    readonly property bool emojiTab: tab === "emoji"
    readonly property bool clipsTab: tab === "clipboard"
    readonly property bool snippetsTab: tab === "snippets"
    readonly property var tabs: ["emoji", "clipboard", "snippets"]
    readonly property var tones: ["✋", "✋🏻", "✋🏼", "✋🏽", "✋🏾", "✋🏿"]
    readonly property var emoji: backend.findEmoji(search.text, group, Preferences.emojiTone)
    readonly property var clips: {
        backend.revision; // Read again when the history changed.
        return backend.findClips(search.text, clipKind);
    }
    readonly property var snippets: {
        backend.revision;
        return asking ? [] : backend.findSnippets(search.text);
    }
    readonly property var currentEmoji: emoji[grid.currentIndex] ?? null
    readonly property var currentClip: clips[list.currentIndex] ?? null
    readonly property var currentSnippet: snippets[snippetList.currentIndex] ?? null

    function pickCurrent() {
        if (emojiTab && currentEmoji) {
            backend.pick(currentEmoji.text);
        } else if (clipsTab && currentClip) {
            backend.pickClip(currentClip.key);
        } else if (snippetsTab && asking) {
            backend.pickSnippet(asking.name, search.text);
        } else if (snippetsTab && currentSnippet) {
            pickSnippet(currentSnippet);
        }
    }

    // A snippet with an {argument} asks for it in the search field first.
    function pickSnippet(snippet) {
        if (!snippet.asks) {
            backend.pickSnippet(snippet.name, "");
            return;
        }
        asking = snippet;
        search.clear();
        search.forceActiveFocus();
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
            return true;
        }
        const view = clipsTab ? list : snippetList;
        if (key === Qt.Key_Up)
            view.decrementCurrentIndex();
        else if (key === Qt.Key_Down)
            view.incrementCurrentIndex();
        else
            return false; // Left and Right move in the search text.
        return true;
    }

    function handleKey(event) {
        switch (event.key) {
        case Qt.Key_Escape:
            if (root.asking)
                root.asking = null;
            else
                root.hide();
            return true;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            root.pickCurrent();
            return true;
        case Qt.Key_Tab:
        case Qt.Key_Backtab:
            {
                const step = event.key === Qt.Key_Tab ? 1 : root.tabs.length - 1;
                root.tab = root.tabs[(root.tabs.indexOf(root.tab) + step) % root.tabs.length];
                return true;
            }
        case Qt.Key_Up:
        case Qt.Key_Down:
        case Qt.Key_Left:
        case Qt.Key_Right:
            return root.asking ? false : root.move(event.key);
        case Qt.Key_Delete:
            // At the end of the search text, Delete removes the chosen clip.
            if (!root.clipsTab || !root.currentClip || search.cursorPosition < search.text.length)
                return false;
            root.backend.remove(root.currentClip.key);
            return true;
        case Qt.Key_P:
            if (!root.clipsTab || !root.currentClip || !(event.modifiers & Qt.ControlModifier))
                return false;
            root.backend.pin(root.currentClip.key, !root.currentClip.pinned);
            return true;
        }
        return false;
    }

    title: emojiTab ? qsTr("Emoji") : (clipsTab ? qsTr("Clipboard") : qsTr("Snippets"))
    width: 440
    height: 480
    flags: Qt.FramelessWindowHint
    color: "transparent"
    visible: false

    onVisibleChanged: {
        if (!visible)
            return;
        search.clear();
        group = 0;
        asking = null;
        choosingTone = false;
        grid.currentIndex = 0;
        list.currentIndex = 0;
        snippetList.currentIndex = 0;
        grid.positionViewAtBeginning();
        list.positionViewAtBeginning();
        search.forceActiveFocus();
    }
    onActiveChanged: {
        if (!active && visible)
            root.hide();
    }
    onTabChanged: {
        asking = null;
        choosingTone = false;
        search.clear();
        search.forceActiveFocus();
    }
    onEmojiChanged: grid.currentIndex = 0
    onGroupChanged: grid.positionViewAtBeginning()
    onClipKindChanged: list.currentIndex = 0

    Rectangle {
        anchors.fill: parent
        radius: Tokens.radiusTransient
        color: Tokens.surface
        border.color: Tokens.border
    }

    Segmented {
        id: tabBar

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
            },
            {
                value: "snippets",
                label: qsTr("Snippets")
            }
        ]
        current: root.tab
        onChosen: value => root.tab = value
    }

    // Skin tone: the current one, and the six to choose from when it is pressed.
    IconButton {
        id: toneButton

        visible: root.emojiTab
        anchors.verticalCenter: tabBar.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padMedium
        text: root.tones[Preferences.emojiTone] ?? root.tones[0]
        label: qsTr("Skin tone")
        checked: root.choosingTone
        activeFocusOnTab: false
        onActivated: {
            root.choosingTone = !root.choosingTone;
            search.forceActiveFocus();
        }
    }
    Rectangle {
        visible: root.emojiTab && root.choosingTone
        z: 1
        anchors.top: toneButton.bottom
        anchors.topMargin: 2
        anchors.right: toneButton.right
        width: toneRow.width + 2 * Tokens.padSmall
        height: toneRow.height + 2 * Tokens.padSmall
        radius: Tokens.radiusCard
        color: Tokens.surface
        border.color: Tokens.border

        Row {
            id: toneRow

            anchors.centerIn: parent
            spacing: 2

            Repeater {
                model: root.tones

                IconButton {
                    required property string modelData
                    required property int index

                    text: modelData
                    label: [qsTr("No skin tone"), qsTr("Light skin tone"), qsTr("Medium-light skin tone"), qsTr("Medium skin tone"), qsTr("Medium-dark skin tone"), qsTr("Dark skin tone")][index]
                    checked: Preferences.emojiTone === index
                    activeFocusOnTab: false
                    onActivated: {
                        Preferences.emojiTone = index;
                        root.choosingTone = false;
                        search.forceActiveFocus();
                    }
                }
            }
        }
    }

    // Search field; it keeps the keyboard throughout. It also takes a snippet's argument.
    Rectangle {
        id: searchBox

        anchors.top: tabBar.bottom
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
            Accessible.name: root.asking ? qsTr("What goes into “%1”").arg(root.asking.name) : (root.emojiTab ? qsTr("Search emoji") : (root.clipsTab ? qsTr("Search the clipboard history") : qsTr("Search snippets")))
            Accessible.description: qsTr("Arrows choose, Enter picks, Tab changes between emoji, clipboard and snippets, Escape closes.")
            onTextChanged: {
                list.currentIndex = 0;
                snippetList.currentIndex = 0;
            }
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
        cellWidth: Math.floor(width / 9)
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

    // Clipboard: the kind shown and what to do with the whole history, then the clips.
    Item {
        id: clipTools

        visible: root.clipsTab && root.backend.historyOn
        anchors.top: searchBox.bottom
        anchors.topMargin: Tokens.padSmall
        x: Tokens.padMedium
        width: parent.width - 2 * Tokens.padMedium
        height: Math.max(kinds.height, historyButtons.height)

        Segmented {
            id: kinds

            anchors.verticalCenter: parent.verticalCenter
            options: [
                {
                    value: "",
                    label: qsTr("All")
                },
                {
                    value: "text",
                    label: qsTr("Text")
                },
                {
                    value: "link",
                    label: qsTr("Links")
                },
                {
                    value: "picture",
                    label: qsTr("Pictures")
                },
                {
                    value: "colour",
                    label: qsTr("Colours")
                }
            ]
            current: root.clipKind
            onChosen: value => {
                root.clipKind = value;
                search.forceActiveFocus();
            }
        }
        Row {
            id: historyButtons

            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            spacing: 2

            IconButton {
                icon: root.backend.paused ? "play" : "pause"
                checked: root.backend.paused
                label: root.backend.paused ? qsTr("Paused: nothing new is kept. Go on with the history") : qsTr("Pause the history")
                activeFocusOnTab: false
                onActivated: root.backend.setPaused(!root.backend.paused)
            }
            IconButton {
                icon: "trash"
                label: qsTr("Clear all, but the pinned clips")
                activeFocusOnTab: false
                onActivated: root.backend.clear()
            }
        }
    }
    ListView {
        id: list

        visible: root.clipsTab && root.backend.historyOn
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
            readonly property bool picture: modelData.kind === "picture"
            readonly property bool colour: modelData.kind === "colour"
            readonly property bool link: modelData.kind === "link"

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
                height: card.picture ? 96 : Math.max(clipText.height, mark.height)

                // A colour's swatch, or a link's icon.
                Rectangle {
                    id: mark

                    visible: card.colour || card.link
                    width: visible ? 24 : 0
                    height: width
                    radius: Tokens.radiusControl
                    color: card.colour ? card.modelData.colour : "transparent"
                    border.color: Tokens.border
                    border.width: card.colour ? 1 : 0

                    Icon {
                        visible: card.link
                        anchors.fill: parent
                        name: "link"
                        color: Tokens.muted
                    }
                }
                Text {
                    id: clipText

                    visible: !card.picture
                    x: mark.visible ? mark.width + Tokens.padSmall : 0
                    anchors.verticalCenter: mark.visible ? mark.verticalCenter : undefined
                    width: parent.width - x
                    text: card.modelData.text
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    wrapMode: card.link ? Text.WrapAnywhere : Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    Component.onCompleted: if (card.colour)
                        font.family = "monospace"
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
        visible: root.clipsTab && (!root.backend.historyOn || list.count === 0)
        anchors.centerIn: parent
        width: parent.width - 4 * Tokens.padLarge
        spacing: Tokens.padMedium

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: !root.backend.historyOn ? qsTr("The clipboard history is off.") : (search.text === "" && root.clipKind === "" ? qsTr("Nothing copied yet. Copy some text or a picture, and it shows up here.") : qsTr("Nothing found"))
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
        TextButton {
            visible: !root.backend.historyOn
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Turn it on")
            onClicked: root.backend.runCommand("app.settings")
        }
    }

    // Snippets: name and text, as cards.
    ListView {
        id: snippetList

        visible: root.snippetsTab && !root.asking
        anchors.top: searchBox.bottom
        anchors.topMargin: Tokens.padSmall
        anchors.bottom: footer.top
        x: Tokens.padMedium
        width: parent.width - 2 * Tokens.padMedium
        clip: true
        spacing: Tokens.padSmall
        model: root.snippets
        highlightMoveDuration: 0
        boundsBehavior: Flickable.StopAtBounds
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Snippets")

        delegate: Rectangle {
            id: snippetCard

            required property var modelData
            required property int index

            width: ListView.view.width
            height: Math.max(snippetText.height, removeSnippet.height) + 2 * Tokens.padMedium
            radius: Tokens.radiusCard
            color: ListView.isCurrentItem ? Tokens.selected : Tokens.canvas
            border.color: Tokens.border
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.name
            Accessible.description: modelData.text
            Accessible.selected: ListView.isCurrentItem

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onPositionChanged: snippetList.currentIndex = snippetCard.index
                onClicked: root.pickSnippet(snippetCard.modelData)
            }
            Column {
                id: snippetText

                x: Tokens.padMedium
                y: Tokens.padMedium
                width: removeSnippet.x - x - Tokens.padSmall
                spacing: 2

                Text {
                    width: parent.width
                    text: snippetCard.modelData.name
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                Text {
                    width: parent.width
                    text: snippetCard.modelData.text
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
            }
            IconButton {
                id: removeSnippet

                x: snippetCard.width - width - Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                icon: "trash"
                label: qsTr("Delete the snippet")
                activeFocusOnTab: false
                onActivated: root.backend.removeSnippet(snippetCard.modelData.name)
            }
        }
    }
    Column {
        visible: root.snippetsTab && !root.asking && snippetList.count === 0
        anchors.centerIn: parent
        width: parent.width - 4 * Tokens.padLarge
        spacing: Tokens.padMedium

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: search.text === "" ? qsTr("No snippets yet. A snippet is a text you type often, such as an address or a reply.") : qsTr("Nothing found")
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
        TextButton {
            visible: search.text === ""
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("New snippet")
            onClicked: root.backend.runCommand("page.new-snippet")
        }
    }
    // The snippet whose argument is being typed.
    Text {
        visible: root.snippetsTab && root.asking !== null
        anchors.top: searchBox.bottom
        anchors.topMargin: Tokens.padMedium
        x: Tokens.padMedium
        width: parent.width - 2 * Tokens.padMedium
        text: root.asking ? root.asking.text : ""
        color: Tokens.muted
        font.pointSize: Tokens.textHint
        wrapMode: Text.Wrap
        maximumLineCount: 8
        elide: Text.ElideRight
        textFormat: Text.PlainText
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
                const keys = root.asking ? qsTr("Enter puts it in, Escape goes back") : (root.backend.canType ? qsTr("Enter types it in") : qsTr("Enter copies; paste with Ctrl+V"));
                return root.emojiTab && root.currentEmoji ? root.currentEmoji.text + "  " + root.currentEmoji.name + "  ·  " + keys : keys;
            }
            color: Tokens.muted
            font.pointSize: Tokens.textHint
            elide: Text.ElideRight
        }
    }
}
