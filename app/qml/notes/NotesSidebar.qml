// SPDX-License-Identifier: GPL-3.0-or-later
// All pages (NOT-020): a search, the pinned ones, and the tree, where a page can hold others. It is
// at the side of the full notes window and fills the small one while that shows all notes (Ctrl+P).
// Arrows choose, Enter opens, Right and Left show and hide the pages inside, F2 renames and Delete
// moves to the trash. Dragging puts a page into another; below the last one is the top.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: root

    required property NotesBackend backend
    property bool showsDeleted: false
    required property var menuKey // function(event): bool, for an open menu.
    // The search shows only while it is used, and has the keyboard then.
    property bool searching: false
    // What the list shows; see refresh().
    property var rows: []
    signal opened(string file, bool newTab)
    signal wentBack // Escape: to the text.
    signal menuWanted(var page, point place)
    signal createWanted(string stem)
    signal typesWanted(point place)

    function start(): void {
        showsDeleted = false;
        searching = true;
        search.clear();
        refresh();
        list.currentIndex = Math.max(0, rows.findIndex(page => page.file === backend.file));
        search.forceActiveFocus();
    }
    // Reads the pages again. The list stays as it is when nothing changed, as this runs about each
    // second while someone types.
    function refresh(): void {
        if (!visible)
            return;
        const now = showsDeleted ? backend.deletedPages() : rowsOf(search.text);
        if (JSON.stringify(now) === JSON.stringify(rows))
            return;
        const at = list.currentIndex, y = list.contentY;
        rows = now;
        list.currentIndex = Math.min(at, now.length - 1);
        list.contentY = Math.max(0, Math.min(y, list.contentHeight - list.height));
    }
    // What is found, or without a search the pinned pages and then all of them.
    function rowsOf(words: string): var {
        if (words !== "")
            return backend.find(words);
        const row = (page, section) => Object.assign({}, page, {
                section
            });
        return backend.pinnedPages().map(page => row(page, qsTr("Pinned"))).concat(backend.tree().map(page => row(page, qsTr("Pages"))));
    }
    function open(index: int, newTab: bool): void {
        const page = rows[index];
        if (!page)
            return;
        if (showsDeleted) {
            showsDeleted = false;
            backend.putBack(index);
        } else if (page.file !== "") {
            opened(page.file, newTab);
        } else {
            backend.toggleInside(page.stem);
        }
    }
    function handleKey(event): bool {
        if (menuKey(event))
            return true;
        const page = rows[list.currentIndex];
        const control = (event.modifiers & Qt.ControlModifier) !== 0;
        const tree = page && !showsDeleted && search.text === "" && (page.stem ?? "") !== "";
        switch (event.key) {
        case Qt.Key_Up:
            list.decrementCurrentIndex();
            return true;
        case Qt.Key_Down:
            list.incrementCurrentIndex();
            return true;
        case Qt.Key_Right:
        case Qt.Key_Left:
            if (!tree || !page.hasInside || page.isOpen === (event.key === Qt.Key_Right))
                return false;
            backend.toggleInside(page.stem);
            return true;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            open(list.currentIndex, control);
            return true;
        case Qt.Key_Escape:
            if (showsDeleted)
                showsDeleted = false;
            else
                wentBack();
            return true;
        case Qt.Key_Menu:
            if (page && !showsDeleted)
                menuWanted(page, list.currentItem ? list.currentItem.mapToItem(null, Tokens.padLarge, list.currentItem.height) : Qt.point(0, 0));
            return true;
        case Qt.Key_F2:
            if (page && !showsDeleted)
                backend.askRename(page.file || page.stem);
            return true;
        case Qt.Key_Delete:
            // At the end of the search text, Delete is for the chosen page.
            if (!page || showsDeleted || search.cursorPosition < search.text.length)
                return false;
            backend.askRemove(page.file || page.stem);
            return true;
        }
        return false;
    }

    onVisibleChanged: refresh()
    onShowsDeletedChanged: refresh()

    Connections {
        function onChanged() {
            later.restart();
        }

        target: root.backend
    }
    Timer {
        id: later

        interval: 0
        onTriggered: root.refresh()
    }
    TextInput {
        id: search

        x: Tokens.padSmall
        y: visible ? Tokens.padSmall : 0
        width: parent.width - 2 * x
        height: visible ? 36 : 0
        visible: root.searching
        leftPadding: 30
        verticalAlignment: TextInput.AlignVCenter
        color: Tokens.text
        selectionColor: Tokens.focus
        selectedTextColor: Tokens.surface
        font.pointSize: Tokens.textBody
        clip: true
        activeFocusOnTab: true
        Accessible.role: Accessible.EditableText
        Accessible.name: root.showsDeleted ? qsTr("Recently deleted") : qsTr("Search pages")
        Accessible.description: qsTr("Arrows choose, Enter opens, Delete moves the page to the trash, Escape goes back.")
        onActiveFocusChanged: if (!activeFocus && text === "" && !root.showsDeleted)
            root.searching = false
        onTextChanged: {
            root.showsDeleted = false;
            root.refresh();
            list.currentIndex = 0;
        }
        Keys.onPressed: event => {
            event.accepted = root.handleKey(event);
        }

        Rectangle {
            z: -1
            anchors.fill: parent
            radius: Tokens.radiusControl
            color: Tokens.canvas
            border.color: search.activeFocus ? Tokens.focus : Tokens.border
        }
        Icon {
            x: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            width: 14
            height: 14
            name: root.showsDeleted ? "trash" : "search"
            color: Tokens.muted
        }
        Text {
            anchors.fill: parent
            leftPadding: search.leftPadding
            verticalAlignment: Text.AlignVCenter
            visible: search.text === ""
            text: search.Accessible.name
            color: Tokens.muted
            font: search.font
            Accessible.ignored: true
        }
    }
    Text {
        visible: list.count === 0
        width: parent.width - 2 * Tokens.padLarge
        anchors.centerIn: list
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: root.showsDeleted ? qsTr("No deleted pages are in the trash") : (search.text === "" ? qsTr("No pages yet") : qsTr("Nothing found"))
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }
    ListView {
        id: list

        property string dragged // The page that is dragged.
        property int target: -1

        anchors.top: search.bottom
        anchors.topMargin: Tokens.padSmall
        anchors.bottom: foot.top
        width: parent.width
        clip: true
        model: root.rows
        highlightMoveDuration: 0
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        Accessible.role: Accessible.List
        Accessible.name: root.showsDeleted ? qsTr("Recently deleted") : qsTr("Pages")

        delegate: Item {
            id: row

            required property var modelData
            required property int index
            readonly property bool headed: (modelData.section ?? "") !== "" && modelData.section !== root.rows[index - 1]?.section
            readonly property string under: root.showsDeleted ? modelData.details : (search.text !== "" ? [modelData.pin > 0 ? "Ctrl+" + modelData.pin : "", modelData.details ?? "", modelData.excerpt ?? ""].filter(part => part !== "").join("  ·  ") : "")
            readonly property bool open: !root.showsDeleted && (modelData.file ?? "") !== "" && modelData.file === root.backend.file
            readonly property bool current: ListView.isCurrentItem && search.activeFocus

            width: ListView.view.width
            height: line.height + (headed ? 26 : 0)
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.title
            Accessible.description: under
            Accessible.selected: ListView.isCurrentItem
            Accessible.onPressAction: root.open(index, false)

            Text {
                visible: row.headed
                x: Tokens.padMedium
                height: 26
                verticalAlignment: Text.AlignBottom
                bottomPadding: 3
                text: row.headed ? row.modelData.section : ""
                textFormat: Text.PlainText
                color: Tokens.muted
                font.pointSize: Tokens.textHint
                font.weight: Font.Medium
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Rectangle {
                id: line

                anchors.bottom: parent.bottom
                x: Tokens.space
                width: parent.width - 2 * x
                height: row.under !== "" ? 48 : 36
                radius: Tokens.radiusControl
                color: row.current || row.open ? Tokens.selected : (mouse.containsMouse ? Tokens.elevated : "transparent")
                border.color: Tokens.focus
                border.width: list.target === row.index ? Tokens.focusWidth : 0

                MouseArea {
                    id: mouse

                    property point from

                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
                    preventStealing: list.dragged !== ""
                    onPressed: event => {
                        from = Qt.point(event.x, event.y);
                        list.currentIndex = row.index;
                    }
                    onPositionChanged: event => {
                        const movable = !root.showsDeleted && (row.modelData.stem ?? "") !== "";
                        if (!(pressedButtons & Qt.LeftButton) || !movable)
                            return;
                        if (list.dragged === "" && Math.abs(event.y - from.y) < 12)
                            return;
                        list.dragged = row.modelData.file || row.modelData.stem;
                        const at = mapToItem(list.contentItem, event.x, event.y);
                        list.target = list.indexAt(at.x, at.y);
                    }
                    onReleased: event => {
                        const page = list.dragged, to = list.target;
                        list.dragged = "";
                        list.target = -1;
                        if (page !== "") {
                            // Into the page there; onto its own row or a file, nothing happens.
                            const target = to < 0 ? "" : (root.rows[to].stem ?? "");
                            const holds = to < 0 || target !== "" && target !== root.rows[to].file;
                            if (holds && to !== row.index)
                                root.backend.movePage(page, target);
                        } else if (event.button === Qt.RightButton) {
                            if (!root.showsDeleted)
                                root.menuWanted(row.modelData, mapToItem(null, event.x, event.y));
                        } else {
                            root.open(row.index, event.button === Qt.MiddleButton || (event.modifiers & Qt.ControlModifier) !== 0);
                        }
                    }
                    onCanceled: {
                        list.dragged = "";
                        list.target = -1;
                    }
                }
                Icon {
                    id: arrow

                    visible: row.modelData.hasInside ?? false
                    x: Tokens.space + 14 * (row.modelData.depth ?? 0)
                    anchors.verticalCenter: parent.verticalCenter
                    width: 12
                    height: 12
                    rotation: row.modelData.isOpen ? 90 : 0
                    name: "chevron"
                    color: Tokens.muted

                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -6
                        Accessible.role: Accessible.Button
                        Accessible.name: row.modelData.isOpen ? qsTr("Hide the pages inside") : qsTr("Show the pages inside")
                        Accessible.onPressAction: root.backend.toggleInside(row.modelData.stem)
                        onClicked: root.backend.toggleInside(row.modelData.stem)
                    }
                }
                Icon {
                    id: sign

                    readonly property string own: row.modelData.icon ?? ""

                    visible: own === ""
                    x: Tokens.space + 16 + 14 * (row.modelData.depth ?? 0)
                    anchors.verticalCenter: parent.verticalCenter
                    width: 15
                    height: 15
                    name: (row.modelData.file ?? "") === "" && !root.showsDeleted ? "folder" : "note"
                    color: Tokens.muted
                }
                Column {
                    x: sign.x + (sign.visible ? sign.width + Tokens.padSmall : 0)
                    width: (tools.visible ? tools.x : parent.width - Tokens.padSmall) - x
                    anchors.verticalCenter: parent.verticalCenter

                    Text {
                        width: parent.width
                        text: ((row.modelData.icon ?? "") !== "" ? row.modelData.icon + " " : "") + row.modelData.title
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: (row.modelData.file ?? "") === "" && !root.showsDeleted ? Tokens.muted : Tokens.text
                        font.pointSize: Tokens.textBody
                        font.weight: row.open ? Font.DemiBold : Font.Normal
                    }
                    Text {
                        visible: text !== ""
                        width: parent.width
                        text: row.under
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                }
                Row {
                    id: tools

                    spacing: 10
                    visible: !root.showsDeleted && (mouse.containsMouse || insideMouse.containsMouse || moreMouse.containsMouse)
                    x: parent.width - width - Tokens.space
                    anchors.verticalCenter: parent.verticalCenter

                    Icon {
                        width: 14
                        height: 14
                        visible: (row.modelData.stem ?? "") !== "" && row.modelData.stem !== row.modelData.file
                        name: "plus"
                        color: Tokens.muted

                        MouseArea {
                            id: insideMouse

                            anchors.fill: parent
                            anchors.margins: -6
                            hoverEnabled: true
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("New page inside %1").arg(row.modelData.title)
                            Accessible.onPressAction: root.createWanted(row.modelData.stem)
                            onClicked: root.createWanted(row.modelData.stem)
                        }
                    }
                    Icon {
                        width: 14
                        height: 14
                        name: "sliders"
                        color: Tokens.muted

                        MouseArea {
                            id: moreMouse

                            anchors.fill: parent
                            anchors.margins: -6
                            hoverEnabled: true
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Actions for %1").arg(row.modelData.title)
                            Accessible.onPressAction: root.menuWanted(row.modelData, mapToItem(null, 0, height))
                            onClicked: root.menuWanted(row.modelData, mapToItem(null, 0, height))
                        }
                    }
                }
            }
        }
    }
    Row {
        id: foot

        anchors.bottom: parent.bottom
        x: Tokens.space
        height: 40
        spacing: 2

        IconButton {
            id: typesButton

            anchors.verticalCenter: parent.verticalCenter
            icon: "layers"
            label: qsTr("New page of a type (Ctrl+Shift+N)")
            onActivated: root.typesWanted(mapToItem(null, 0, 0))
        }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon: "calendar"
            text: root.width >= 250 ? qsTr("Today") : ""
            label: qsTr("Today's page (Ctrl+Shift+D)")
            onActivated: root.backend.openToday()
        }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon: "trash"
            text: root.width >= 330 ? qsTr("Deleted") : ""
            checked: root.showsDeleted
            label: qsTr("Recently deleted")
            onActivated: {
                root.searching = true;
                search.clear();
                root.showsDeleted = !root.showsDeleted;
                list.currentIndex = 0;
                search.forceActiveFocus();
            }
        }
    }
}
