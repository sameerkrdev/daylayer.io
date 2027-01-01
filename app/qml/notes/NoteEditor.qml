// SPDX-License-Identifier: GPL-3.0-or-later
// The text of the open page or file, and what is drawn in and around it (NOT-090 to NOT-105): boxes,
// bullets, code, callouts, pictures in their place, fold arrows and line numbers, all from
// NoteView::marks; the handle and "+" beside each block; the bar over chosen words; the preview of
// a Markdown page; and the pages that link here. The window gives it the keys (`handleKey`) and
// opens the menus it asks for.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: root

    required property NotesBackend backend
    required property var handleKey // function(event): bool
    required property var barFormats // [{id, title, icon, keys}] for the bar over chosen words.
    property bool previewing: false
    readonly property NoteViewBackend view: backend.view
    readonly property string kind: backend.kind
    readonly property bool isPage: ["page", "tasks", "markdown"].includes(kind)
    readonly property bool isCode: kind === "code" || kind === "json"
    readonly property bool signs: Preferences.notesSigns || kind === "markdown"
    readonly property var look: backend.look
    readonly property real textSize: Tokens.textBody * Preferences.notesZoom / 100 * (look.small ? 0.85 : 1)
    readonly property bool wraps: isPage || Preferences.notesWrap
    readonly property alias text: editor
    readonly property bool empty: editor.length === 0
    readonly property bool sideBySide: previewing && width > 760
    readonly property var formatted: ["bold", "italic", "underline", "strike", "mark", "code", "link"]
    signal blockMenuWanted(int position, point place)
    signal insertWanted(int position)
    signal turnMenuWanted(point place)
    signal languageWanted(int position, point place)
    signal edited
    signal cursorMoved
    signal formatWanted(string id)
    signal typeWanted(string id)
    signal typesWanted(point place)

    function select(range: point): bool {
        if (range.x < 0)
            return false;
        editor.select(range.x, range.y);
        return true;
    }
    // One change to the text; false when there is nothing to change.
    function format(what: string): bool {
        return select(view.format(what, editor.selectionStart, editor.selectionEnd));
    }
    // Puts words in the place of what is chosen.
    function insert(words: string): void {
        if (backend.locked)
            return;
        editor.remove(editor.selectionStart, editor.selectionEnd);
        editor.insert(editor.cursorPosition, words);
    }
    function goTo(position: int): void {
        if (position >= 0)
            editor.cursorPosition = Math.min(position, editor.length);
        focusText();
    }
    function focusText(): void {
        if (previewing && !sideBySide)
            preview.forceActiveFocus();
        else
            editor.forceActiveFocus();
    }
    // Where the cursor is, in the window.
    function cursorPlace(): point {
        return editor.mapToItem(null, editor.cursorRectangle.x, editor.cursorRectangle.y + editor.cursorRectangle.height);
    }
    function applyStyle(): void {
        view.setStyle(Tokens.muted, Tokens.focus, Tokens.fill, Qt.alpha(Tokens.focus, 0.3), textSize, signs, Tokens.dark);
    }
    function applyRange(): void {
        const margin = page.height;
        view.setRange(page.contentY - editor.y - margin, page.contentY - editor.y + page.height + margin, editor.width);
    }

    Component.onCompleted: {
        view.attach(editor.textDocument);
        applyStyle();
    }
    onTextSizeChanged: applyStyle()
    onSignsChanged: applyStyle()

    Connections {
        function onDarkChanged() {
            root.applyStyle();
        }
        function onFocusChanged() {
            root.applyStyle();
        }

        target: Tokens
    }
    Connections {
        function onLoaded(text: string, cursor: int) {
            editor.clear(); // Undo does not go back into another page.
            editor.text = text;
            editor.cursorPosition = Math.min(Math.max(0, cursor), editor.length);
            page.contentY = 0;
            page.contentX = 0;
            page.follow(editor.cursorRectangle);
        }
        function onInsertWanted(text: string) {
            root.insert(text);
        }

        target: root.backend
    }
    Connections {
        function onCursorWanted(position: int) {
            editor.cursorPosition = position;
        }

        target: root.view
    }

    Flickable {
        id: page

        readonly property int before: 60 // Room for the handles or the line numbers.
        readonly property int after: 40
        readonly property real room: width - before - after
        // About as wide as lines read well, unless the page is set to be wide.
        readonly property real column: root.isPage && !root.look.wide ? Math.min(720, room) : room

        // Keeps the cursor in view while typing.
        function follow(r) {
            const top = r.y + editor.y, bottom = top + r.height;
            if (contentY > top)
                contentY = Math.max(0, top - 8);
            else if (contentY + height < bottom)
                contentY = bottom - height;
            if (root.wraps)
                return;
            const x = r.x + editor.x;
            if (contentX + before > x)
                contentX = Math.max(0, x - before);
            else if (contentX + width - after < x)
                contentX = x - width + after;
        }

        visible: !root.previewing || root.sideBySide
        width: root.sideBySide ? root.width / 2 : root.width
        height: root.height
        contentWidth: root.wraps ? width : Math.max(width, editor.x + editor.width + after)
        contentHeight: Math.max(height, editor.y + editor.height + links.height)
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        onContentYChanged: range.restart()
        onHeightChanged: range.restart()

        // Which line the pointer is beside or over.
        HoverHandler {
            id: hover

            property int line: -1

            onPointChanged: {
                if (!root.isPage || root.backend.locked || grip.pressed)
                    return;
                const y = point.position.y - editor.y;
                line = y < 0 || y > editor.contentHeight ? -1 : root.view.startOf(editor.positionAt(0, y));
            }
            onHoveredChanged: forget.restart()
        }
        // The pointer may only have gone on to the handle.
        Timer {
            id: forget

            interval: 200
            onTriggered: if (!hover.hovered && !plus.containsMouse && !grip.containsMouse && !grip.pressed)
                hover.line = -1
        }
        Timer {
            id: range

            interval: 0
            onTriggered: root.applyRange()
        }

        // A name for what has none in its text, and the icon of a page.
        Row {
            id: head

            visible: root.isPage && !root.backend.locked && root.backend.path === ""
            x: editor.x
            y: Tokens.space
            height: 28
            opacity: headHover.hovered ? 1 : 0

            IconButton {
                height: 26
                icon: "emoji"
                text: root.backend.icon === "" ? qsTr("Add an icon") : qsTr("Change the icon")
                activeFocusOnTab: false
                onActivated: root.formatWanted("icon")
            }
            HoverHandler {
                id: headHover
            }
        }

        TextEdit {
            id: editor

            x: page.before + (root.wraps ? Math.max(0, (page.room - page.column) / 2) : 0)
            y: 36
            width: root.wraps ? page.column : Math.max(page.room, contentWidth)
            height: Math.max(page.height - y - links.height, contentHeight)
            textFormat: TextEdit.PlainText
            wrapMode: root.wraps ? TextEdit.Wrap : TextEdit.NoWrap
            color: Tokens.text
            selectionColor: Tokens.focus
            selectedTextColor: Tokens.surface
            selectByMouse: true
            selectByKeyboard: true
            persistentSelection: true
            readOnly: root.backend.locked
            font.pointSize: root.textSize
            font.family: root.isCode || root.look.font === "mono" ? "monospace" : (root.look.font === "serif" ? "serif" : Application.font.family)
            tabStopDistance: Preferences.notesTabWidth * space.advanceWidth
            Accessible.role: Accessible.EditableText
            Accessible.name: root.backend.title || qsTr("New page")
            Accessible.description: qsTr("Ctrl+K lists the actions, Ctrl+P all pages, / the blocks, Escape closes.")
            Accessible.readOnly: readOnly
            onTextChanged: {
                root.backend.edited();
                root.edited();
            }
            onCursorPositionChanged: {
                root.view.cursorMoved(cursorPosition, selectionStart, selectionEnd);
                root.cursorMoved();
            }
            onSelectedTextChanged: root.view.cursorMoved(cursorPosition, selectionStart, selectionEnd)
            onCursorRectangleChanged: page.follow(cursorRectangle)
            onWidthChanged: range.restart()
            onActiveFocusChanged: root.view.setFocused(activeFocus)
            Keys.onPressed: event => {
                event.accepted = root.handleKey(event);
            }

            TextMetrics {
                id: space

                font: editor.font
                text: " "
            }

            // Behind the text: code, quotes and callouts.
            Repeater {
                model: root.view.marks.filter(mark => ["code", "quote", "note", "tip", "warning"].includes(mark.kind))

                Rectangle {
                    id: block

                    required property var modelData
                    readonly property bool isCode: modelData.kind === "code"
                    readonly property bool isQuote: modelData.kind === "quote"
                    readonly property color tint: ({
                            note: Tokens.focus,
                            tip: "#30A46C",
                            warning: "#E5A000"
                        })[modelData.kind] ?? Tokens.border

                    z: -1
                    x: isQuote ? 0 : -8
                    y: modelData.y
                    width: isQuote ? 3 : editor.width + 16
                    height: modelData.height
                    radius: isQuote ? 1.5 : 8
                    color: isCode ? Tokens.canvas : (isQuote ? Tokens.border : Qt.alpha(tint, 0.13))
                    border.color: isCode ? Tokens.border : "transparent"

                    Rectangle {
                        visible: !block.isCode && !block.isQuote
                        width: 3
                        height: parent.height
                        radius: 1.5
                        color: block.tint
                    }
                }
            }
            // The name of a callout, and of a code block with a button that copies it.
            Repeater {
                model: root.view.marks.filter(mark => mark.on && ["code", "note", "tip", "warning"].includes(mark.kind))

                Row {
                    id: corner

                    required property var modelData
                    readonly property bool isCode: modelData.kind === "code"

                    anchors.right: editor.right
                    y: modelData.y + 1
                    spacing: 2

                    IconButton {
                        height: 22
                        text: corner.isCode ? (corner.modelData.text || qsTr("Text")) : ({
                                note: qsTr("Note"),
                                tip: qsTr("Tip"),
                                warning: qsTr("Warning")
                            })[corner.modelData.kind]
                        label: corner.isCode ? qsTr("Choose the language") : qsTr("Choose the colour")
                        activeFocusOnTab: false
                        onActivated: {
                            const place = mapToItem(null, 0, height);
                            if (corner.isCode)
                                root.languageWanted(corner.modelData.at, place);
                            else
                                root.blockMenuWanted(corner.modelData.at, place);
                        }
                    }
                    IconButton {
                        visible: corner.isCode
                        width: 26
                        height: 22
                        icon: "clipboard"
                        label: qsTr("Copy the code")
                        activeFocusOnTab: false
                        onActivated: root.view.copyCode(corner.modelData.at)
                    }
                }
            }
            Repeater {
                model: root.view.marks.filter(mark => mark.kind === "rule")

                Rectangle {
                    required property var modelData

                    y: modelData.y + modelData.height / 2
                    width: editor.width
                    height: 1
                    color: Tokens.border
                }
            }
            // The sign of a list, by its depth.
            Repeater {
                model: root.view.marks.filter(mark => mark.kind === "bullet")

                Rectangle {
                    required property var modelData
                    readonly property real size: Math.max(4, root.textSize * 0.5)

                    x: modelData.x + 1
                    y: modelData.y + (modelData.height - size) / 2
                    width: size
                    height: size
                    radius: size / 2
                    color: Tokens.muted
                }
            }
            Repeater {
                model: root.view.marks.filter(mark => mark.kind === "box")

                Rectangle {
                    id: box

                    required property var modelData
                    readonly property real size: Math.min(modelData.height - 2, Math.max(13, root.textSize * 1.35))

                    x: modelData.x
                    y: modelData.y + (modelData.height - size) / 2
                    width: size
                    height: size
                    radius: 4
                    color: modelData.on ? Tokens.accentFill : Tokens.surface
                    border.color: modelData.on ? Tokens.accentFill : Tokens.muted
                    border.width: 1.5
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: qsTr("Task done")
                    Accessible.checked: modelData.on
                    Accessible.onPressAction: root.view.format("toggleTask", modelData.at, modelData.at)

                    Icon {
                        visible: box.modelData.on
                        anchors.centerIn: parent
                        width: parent.width - 4
                        height: width
                        name: "check"
                        color: Tokens.onAccent
                    }
                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -3
                        enabled: !root.backend.locked
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.view.format("toggleTask", box.modelData.at, box.modelData.at)
                    }
                }
            }
            // Local files only: see core::noteImage().
            Repeater {
                model: root.view.marks.filter(mark => mark.kind === "picture")

                Image {
                    id: picture

                    required property var modelData

                    y: modelData.y
                    width: modelData.width
                    height: modelData.height
                    source: modelData.text
                    sourceSize.width: 2 * width
                    fillMode: Image.PreserveAspectFit
                    horizontalAlignment: Image.AlignLeft
                    asynchronous: true
                    Accessible.role: Accessible.Graphic
                    Accessible.name: qsTr("Picture %1").arg(decodeURIComponent(modelData.text.split("/").pop()))
                }
            }
            Repeater {
                model: root.view.marks.filter(mark => mark.kind === "fold")

                Icon {
                    id: arrow

                    required property var modelData

                    x: -18
                    y: modelData.y + (modelData.height - height) / 2
                    width: 12
                    height: 12
                    // Always there when something is hidden under it.
                    opacity: modelData.on || hover.line === modelData.at ? 1 : 0
                    rotation: modelData.on ? 0 : 90
                    name: "chevron"
                    color: modelData.on ? Tokens.focus : Tokens.muted

                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -3
                        cursorShape: Qt.PointingHandCursor
                        Accessible.role: Accessible.Button
                        Accessible.name: arrow.modelData.on ? qsTr("Show what is under this") : qsTr("Hide what is under this")
                        Accessible.onPressAction: root.view.toggleFold(arrow.modelData.at)
                        onClicked: root.view.toggleFold(arrow.modelData.at)
                    }
                }
            }
            Repeater {
                model: root.view.marks.filter(mark => mark.kind === "number")

                Text {
                    required property var modelData

                    x: -page.before
                    y: modelData.y
                    width: page.before - 14
                    height: modelData.height
                    horizontalAlignment: Text.AlignRight
                    verticalAlignment: Text.AlignVCenter
                    text: modelData.text
                    color: Tokens.muted
                    font: editor.font
                    Accessible.ignored: true
                }
            }
            // The lines of tables.
            Repeater {
                model: root.view.marks.filter(mark => mark.kind === "table" && mark.columns.length > 1)

                Rectangle {
                    id: table

                    required property var modelData
                    readonly property var columns: modelData.columns
                    readonly property var rows: modelData.rows

                    z: -1
                    // The text is low in its line.
                    y: modelData.y + root.textSize * 0.3
                    width: columns[columns.length - 1] + 1
                    height: modelData.height
                    radius: 6
                    color: "transparent"
                    border.color: Tokens.border

                    Rectangle {
                        visible: table.modelData.on
                        width: parent.width
                        height: (table.rows[1] ?? table.modelData.y + table.height) - table.modelData.y
                        topLeftRadius: 6
                        topRightRadius: 6
                        color: Tokens.fill
                        border.color: Tokens.border
                    }
                    Repeater {
                        model: table.rows.slice(1)

                        Rectangle {
                            required property real modelData

                            y: modelData - table.modelData.y
                            width: table.width
                            height: 1
                            color: Tokens.border
                        }
                    }
                    Repeater {
                        model: table.columns.slice(1, -1)

                        Rectangle {
                            required property real modelData

                            x: modelData
                            width: 1
                            height: table.height
                            color: Tokens.border
                        }
                    }
                }
            }
            // Buttons at the table with the cursor.
            Repeater {
                model: root.view.marks.filter(mark => mark.kind === "table" && !root.backend.locked && editor.cursorRectangle.y >= mark.y - 1 && editor.cursorRectangle.y < mark.y + mark.height)

                Row {
                    required property var modelData

                    y: modelData.y + modelData.height
                    z: 1

                    IconButton {
                        height: 24
                        icon: "plus"
                        text: qsTr("Row")
                        activeFocusOnTab: false
                        onActivated: root.format("row")
                    }
                    IconButton {
                        height: 24
                        icon: "plus"
                        text: qsTr("Column")
                        activeFocusOnTab: false
                        onActivated: root.format("column")
                    }
                    IconButton {
                        height: 24
                        icon: "trash"
                        text: qsTr("Row")
                        label: qsTr("Delete the row")
                        activeFocusOnTab: false
                        onActivated: root.format("row-gone")
                    }
                    IconButton {
                        height: 24
                        icon: "trash"
                        text: qsTr("Column")
                        label: qsTr("Delete the column")
                        activeFocusOnTab: false
                        onActivated: root.format("column-gone")
                    }
                }
            }

            // The handle (NOT-105): drag it to move the block, click it for the menu. Keys: Alt+Up and
            // Alt+Down for a line, Ctrl+Shift+K for the menu.
            Item {
                id: beside

                readonly property rect at: hover.line < 0 ? Qt.rect(0, 0, 0, 0) : editor.positionToRectangle(Math.min(hover.line, editor.length))

                visible: hover.line >= 0 && root.isPage && !root.backend.locked
                x: -page.before + 2
                y: at.y + (at.height - height) / 2
                width: 40
                height: 20

                Icon {
                    x: 2
                    anchors.verticalCenter: parent.verticalCenter
                    width: 14
                    height: 14
                    name: "plus"
                    color: plus.containsMouse ? Tokens.text : Tokens.muted

                    MouseArea {
                        id: plus

                        anchors.fill: parent
                        anchors.margins: -3
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("Add a block below")
                        Accessible.onPressAction: root.insertWanted(hover.line)
                        onClicked: root.insertWanted(hover.line)
                        onContainsMouseChanged: forget.restart()
                    }
                }
                Icon {
                    x: 22
                    anchors.verticalCenter: parent.verticalCenter
                    width: 14
                    height: 14
                    name: "bullets"
                    color: grip.containsMouse || grip.pressed ? Tokens.text : Tokens.muted

                    MouseArea {
                        id: grip

                        property real from: 0
                        property int target: -1 // Before which line it goes, or -1.

                        anchors.fill: parent
                        anchors.margins: -3
                        hoverEnabled: true
                        preventStealing: true
                        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("Actions for this block")
                        Accessible.onPressAction: root.blockMenuWanted(hover.line, mapToItem(null, 0, height))
                        onPressed: event => {
                            from = event.y;
                            target = -1;
                        }
                        onPositionChanged: event => {
                            if (!pressed || target < 0 && Math.abs(event.y - from) < 6)
                                return;
                            const y = mapToItem(editor, 0, event.y).y;
                            target = y > editor.contentHeight ? editor.length : root.view.startOf(editor.positionAt(0, y));
                        }
                        onReleased: {
                            const block = hover.line, to = target;
                            target = -1;
                            if (to < 0)
                                root.blockMenuWanted(block, mapToItem(null, 0, height));
                            else if (to !== block)
                                root.select(root.view.moveBlock(block, to));
                        }
                        onCanceled: target = -1
                        onContainsMouseChanged: forget.restart()
                    }
                }
            }
            Rectangle {
                visible: grip.target >= 0
                y: visible ? (grip.target >= editor.length ? editor.contentHeight : editor.positionToRectangle(grip.target).y - 1) : 0
                width: editor.width
                height: 2
                radius: 1
                color: Tokens.focus
            }
            PointHandler {
                id: press

                acceptedButtons: Qt.LeftButton
                onActiveChanged: root.view.setPressed(active)
            }
            TapHandler {
                acceptedModifiers: Qt.ControlModifier
                onTapped: point => root.backend.openLink(editor.positionAt(point.position.x, point.position.y))
            }

            // What an empty page can become.
            Text {
                visible: root.empty
                text: root.isPage ? qsTr("Write something, or / for blocks") : qsTr("Write something")
                color: Tokens.muted
                font: editor.font
                Accessible.ignored: true
            }
            Flow {
                visible: root.empty && root.backend.file === "" && root.backend.path === "" && root.isPage && !root.backend.locked
                y: 2 * editor.cursorRectangle.height + Tokens.padSmall
                width: parent.width
                spacing: Tokens.padSmall

                Repeater {
                    model: [
                        {
                            id: "tasks",
                            title: qsTr("To-do list"),
                            icon: "tasks"
                        },
                        {
                            id: "markdown",
                            title: qsTr("Markdown"),
                            icon: "heading"
                        },
                        {
                            id: "plain",
                            title: qsTr("Plain text"),
                            icon: "text"
                        },
                        {
                            id: "json",
                            title: qsTr("JSON"),
                            icon: "code"
                        },
                        {
                            id: "",
                            title: qsTr("Code and templates…"),
                            icon: "layers"
                        }
                    ]

                    TextButton {
                        required property var modelData

                        text: modelData.title
                        icon: modelData.icon
                        onClicked: {
                            if (modelData.id === "")
                                root.typesWanted(mapToItem(null, 0, height));
                            else
                                root.typeWanted(modelData.id);
                        }
                    }
                }
            }
        }

        // "Linked from" (NOT-024).
        Column {
            id: links

            property var pages: []

            visible: pages.length > 0
            x: editor.x
            y: editor.y + editor.height
            width: page.column
            height: visible ? implicitHeight : 0
            bottomPadding: Tokens.padLarge

            Text {
                width: parent.width
                topPadding: Tokens.padMedium
                text: qsTr("Linked from")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
                font.weight: Font.Medium
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Flow {
                width: parent.width
                spacing: Tokens.space

                Repeater {
                    model: links.pages

                    IconButton {
                        required property var modelData

                        icon: "note"
                        text: modelData.title
                        onActivated: root.backend.open(modelData.file)
                    }
                }
            }
        }
        Connections {
            function onChanged() {
                later.restart();
            }

            target: root.backend
        }
        Timer {
            id: later

            interval: 200
            onTriggered: {
                const pages = root.isPage ? root.backend.linkedFrom() : [];
                if (JSON.stringify(pages) !== JSON.stringify(links.pages))
                    links.pages = pages;
            }
        }
    }

    // The bar over chosen words.
    Pill {
        id: bar

        readonly property rect from: visible ? editor.positionToRectangle(editor.selectionStart) : Qt.rect(0, 0, 0, 0)
        readonly property point place: visible ? Qt.point(editor.x + from.x - page.contentX, editor.y + from.y - page.contentY) : Qt.point(0, 0)

        radius: 8
        visible: root.isPage && page.visible && !root.backend.locked && editor.activeFocus && editor.selectedText.trim() !== "" && !press.active
        x: Math.max(Tokens.space, Math.min(page.width - width - Tokens.space, place.x))
        y: place.y - height - 6 >= 0 ? place.y - height - 6 : Math.min(page.height - height, place.y + from.height + 6)
        width: barRow.implicitWidth + 2 * Tokens.space

        Row {
            id: barRow

            anchors.centerIn: parent

            IconButton {
                height: 30
                text: qsTr("Turn into")
                label: text
                activeFocusOnTab: false
                onActivated: root.turnMenuWanted(mapToItem(null, 0, height))
            }
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 1
                height: 18
                color: Tokens.border
            }
            Repeater {
                model: root.barFormats.filter(format => root.formatted.includes(format.id))

                IconButton {
                    required property var modelData

                    height: 30
                    icon: modelData.icon
                    label: modelData.title + " (" + modelData.keys + ")"
                    activeFocusOnTab: false
                    onActivated: root.formatWanted(modelData.id)
                }
            }
        }
    }

    // The preview of Markdown. It has no pictures and loads nothing; links open with Ctrl+click.
    Rectangle {
        visible: root.previewing
        x: root.sideBySide ? root.width / 2 : 0
        width: root.width - x
        height: root.height
        color: "transparent"

        Rectangle {
            visible: root.sideBySide
            width: 1
            height: parent.height
            color: Tokens.border
        }
        Flickable {
            anchors.fill: parent
            anchors.margins: Tokens.padLarge
            contentHeight: preview.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            TextEdit {
                id: preview

                function show(): void {
                    if (root.previewing)
                        text = root.backend.preview(Tokens.focus);
                }

                width: parent.width
                textFormat: TextEdit.RichText
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                color: Tokens.text
                selectionColor: Tokens.focus
                selectedTextColor: Tokens.surface
                font.pointSize: root.textSize
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Preview")
                Keys.onPressed: event => {
                    event.accepted = root.handleKey(event);
                }

                TapHandler {
                    acceptedModifiers: Qt.ControlModifier
                    onTapped: point => root.backend.openAddress(preview.linkAt(point.position.x, point.position.y))
                }
                Connections {
                    function onDescribed() {
                        preview.show();
                    }

                    target: root.view
                }
            }
        }
    }
    onPreviewingChanged: {
        preview.show();
        focusText();
    }
}
