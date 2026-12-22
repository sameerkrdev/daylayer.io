// SPDX-License-Identifier: GPL-3.0-or-later
// The notes window (see notes.h): one note at a time as plain Markdown, styled while it is typed,
// with a bar of formats, a "/" menu, the note's own pictures, and a list of all notes (Ctrl+P).
// Ctrl+K lists every action with its keys. The editor keeps the keyboard, but in the list.
// GNOME finds the window by its title to keep it over the others, so the title is not translated.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property NotesBackend backend
    property bool browsing: false
    property int slashFrom: -1 // Where the "/" of the open "/" menu is.
    property string slashSign: "/" // Or ":", for emoji.
    readonly property string slashWord: slashFrom >= 0 && editor.cursorPosition > slashFrom ? editor.getText(slashFrom + 1, editor.cursorPosition) : ""
    readonly property real textSize: Tokens.textBody * Preferences.notesZoom / 100
    // Read again with each revision. The compiler drops a property that is read but not used.
    readonly property var notes: backend.revision >= 0 && browsing ? backend.find(search.text) : []
    // What the bar, the "/" menu and the keys do; ids are those of core::formatNote().
    readonly property var formats: [
        {
            id: "heading1",
            title: qsTr("Heading 1"),
            icon: "heading",
            keys: "Ctrl+Alt+1"
        },
        {
            id: "heading2",
            title: qsTr("Heading 2"),
            icon: "heading",
            keys: "Ctrl+Alt+2"
        },
        {
            id: "heading3",
            title: qsTr("Heading 3"),
            icon: "heading",
            keys: "Ctrl+Alt+3"
        },
        {
            id: "tasks",
            title: qsTr("Task list"),
            icon: "tasks",
            keys: "Ctrl+Alt+9"
        },
        {
            id: "bullets",
            title: qsTr("List"),
            icon: "bullets",
            keys: "Ctrl+Alt+8"
        },
        {
            id: "numbers",
            title: qsTr("Numbered list"),
            icon: "numbers",
            keys: "Ctrl+Alt+7"
        },
        {
            id: "quote",
            title: qsTr("Quote"),
            icon: "quote",
            keys: "Ctrl+Alt+Q"
        },
        {
            id: "codeBlock",
            title: qsTr("Code block"),
            icon: "code",
            keys: "Ctrl+Alt+C"
        },
        {
            id: "bold",
            title: qsTr("Bold"),
            icon: "bold",
            keys: "Ctrl+B"
        },
        {
            id: "italic",
            title: qsTr("Italic"),
            icon: "italic",
            keys: "Ctrl+I"
        },
        {
            id: "strike",
            title: qsTr("Strikethrough"),
            icon: "strike",
            keys: "Ctrl+Shift+X"
        },
        {
            id: "code",
            title: qsTr("Code"),
            icon: "code",
            keys: "Ctrl+E"
        },
        {
            id: "link",
            title: qsTr("Link"),
            icon: "link",
            keys: "Ctrl+L"
        },
        {
            id: "picture",
            title: qsTr("Picture…"),
            icon: "image",
            keys: ""
        }
    ]
    readonly property var barFormats: ["heading2", "bold", "italic", "strike", "code", "link", "bullets", "numbers", "tasks", "quote"]
    readonly property var actions: [
        {
            id: "new",
            title: qsTr("New note"),
            icon: "plus",
            keys: "Ctrl+N"
        },
        {
            id: "browse",
            title: qsTr("All notes"),
            icon: "search",
            keys: "Ctrl+P"
        },
        {
            id: "pin",
            title: backend.pinned ? qsTr("Unpin") : qsTr("Pin"),
            icon: "star",
            keys: "Ctrl+Shift+P"
        },
        {
            id: "today",
            title: qsTr("Today's note"),
            icon: "note",
            keys: "Ctrl+D"
        },
        {
            id: "copy-md",
            title: qsTr("Copy as Markdown"),
            icon: "clipboard",
            keys: "Ctrl+Shift+C"
        },
        {
            id: "copy-html",
            title: qsTr("Copy as HTML"),
            icon: "clipboard",
            keys: ""
        },
        {
            id: "copy-txt",
            title: qsTr("Copy as plain text"),
            icon: "clipboard",
            keys: ""
        },
        {
            id: "copy-slide",
            title: qsTr("Copy the slide at the cursor as a picture"),
            icon: "image",
            keys: ""
        },
        {
            id: "export-md",
            title: qsTr("Save a copy in Downloads: Markdown"),
            icon: "folder",
            keys: ""
        },
        {
            id: "export-html",
            title: qsTr("Save a copy in Downloads: HTML"),
            icon: "folder",
            keys: ""
        },
        {
            id: "export-txt",
            title: qsTr("Save a copy in Downloads: plain text"),
            icon: "folder",
            keys: ""
        },
        {
            id: "folder",
            title: qsTr("Show in the folder"),
            icon: "folder",
            keys: ""
        },
        {
            id: "toggleTask",
            title: qsTr("Tick the task"),
            icon: "check",
            keys: "Ctrl+Enter"
        },
        {
            id: "lineUp",
            title: qsTr("Move the line up"),
            icon: "forward",
            keys: "Alt+Up"
        },
        {
            id: "lineDown",
            title: qsTr("Move the line down"),
            icon: "backward",
            keys: "Alt+Down"
        }
    ].concat(formats, [
        {
            id: "larger",
            title: qsTr("Larger text"),
            icon: "plus",
            keys: "Ctrl++"
        },
        {
            id: "smaller",
            title: qsTr("Smaller text"),
            icon: "minus",
            keys: "Ctrl+-"
        },
        {
            id: "normal",
            title: qsTr("Normal text size"),
            icon: "text",
            keys: "Ctrl+0"
        },
        {
            id: "delete",
            title: qsTr("Move to the trash"),
            icon: "trash",
            keys: "Ctrl+Shift+Delete",
            confirm: true // Drawn in red.
        }
    ])

    function zoom(percent) {
        Preferences.notesZoom = Math.max(60, Math.min(300, percent));
    }

    // One change to the text; false when there is nothing to change.
    function format(what) {
        const selected = backend.format(what, editor.selectionStart, editor.selectionEnd);
        if (selected.x < 0)
            return false;
        editor.select(selected.x, selected.y);
        return true;
    }

    function moveItem(from: int, to: int): void {
        const selected = backend.moveItem(from, to);
        if (selected.x >= 0)
            editor.select(selected.x, selected.y);
        editor.forceActiveFocus();
    }

    function run(id) {
        const part = id.split("-");
        switch (id) {
        case "new":
            backend.create();
            break;
        case "browse":
            browse(!browsing);
            return;
        case "pin":
            backend.togglePin(backend.file);
            break;
        case "today":
            backend.openToday();
            break;
        case "folder":
            backend.showInFolder();
            break;
        case "delete":
            backend.remove(backend.file);
            break;
        case "picture":
            backend.choosePicture();
            break;
        case "larger":
            zoom(Preferences.notesZoom + 10);
            break;
        case "smaller":
            zoom(Preferences.notesZoom - 10);
            break;
        case "normal":
            zoom(100);
            break;
        default:
            if (id === "copy-slide")
                backend.copySlide(editor.cursorPosition);
            else if (part[0] === "copy")
                backend.copyAs(part[1]);
            else if (part[0] === "export")
                backend.exportAs(part[1]);
            else
                format(id);
        }
        browsing = false;
        editor.forceActiveFocus();
    }

    function browse(on) {
        browsing = on;
        if (!on) {
            editor.forceActiveFocus();
            return;
        }
        search.clear();
        list.currentIndex = 0;
        search.forceActiveFocus();
    }

    function openNote(index) {
        if (index < 0 || index >= notes.length)
            return;
        const file = notes[index].file;
        browse(false);
        backend.open(file);
    }

    function openActions() {
        slashFrom = -1;
        actionsMenu.open(actions, backend.title);
    }

    // The action whose keys these are, such as "Ctrl+Shift+X"; "" when there is none.
    function actionFor(event) {
        const names = ({});
        names[Qt.Key_Return] = names[Qt.Key_Enter] = "Enter";
        names[Qt.Key_Up] = "Up";
        names[Qt.Key_Down] = "Down";
        names[Qt.Key_Delete] = "Delete";
        names[Qt.Key_Plus] = names[Qt.Key_Equal] = "+";
        names[Qt.Key_Minus] = "-";
        const letter = event.key >= Qt.Key_0 && event.key <= Qt.Key_9 || event.key >= Qt.Key_A && event.key <= Qt.Key_Z;
        const key = names[event.key] ?? (letter ? String.fromCharCode(event.key) : "");
        const control = event.modifiers & Qt.ControlModifier;
        const alt = event.modifiers & Qt.AltModifier;
        if (key === "" || !(control || alt))
            return "";
        // "+" needs Shift on many keyboards.
        const shift = event.modifiers & Qt.ShiftModifier && key !== "+";
        const keys = (control ? "Ctrl+" : "") + (alt ? "Alt+" : "") + (shift ? "Shift+" : "") + key;
        return actions.find(action => action.keys === keys)?.id ?? "";
    }

    function handleKey(event) {
        const control = (event.modifiers & Qt.ControlModifier) !== 0;
        const plain = !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier));
        if (actionsMenu.visible)
            return actionsMenu.handleKey(event);
        if (slashMenu.visible && plain && slashKey(event))
            return true;
        const action = actionFor(event);
        // In the list, only what does not change the note under it.
        if (action !== "" && (!browsing || ["new", "browse", "today", "larger", "smaller", "normal"].includes(action))) {
            run(action);
            return true;
        }
        if (control && !(event.modifiers & (Qt.AltModifier | Qt.ShiftModifier)) && event.key >= Qt.Key_1 && event.key <= Qt.Key_9) {
            browse(false);
            backend.openPinned(event.key - Qt.Key_0);
            return true;
        }
        const alt = (event.modifiers & Qt.AltModifier) !== 0;
        if (control && event.key === Qt.Key_BracketLeft || alt && event.key === Qt.Key_Left) {
            backend.back();
            return true;
        }
        if (control && event.key === Qt.Key_BracketRight || alt && event.key === Qt.Key_Right) {
            backend.forward();
            return true;
        }
        if (control && event.key === Qt.Key_K) {
            openActions();
            return true;
        }
        if (event.key === Qt.Key_Escape) {
            if (browsing)
                browse(false);
            else
                backend.hide();
            return true;
        }
        return browsing ? listKey(event) : editorKey(event, plain);
    }

    function listKey(event) {
        const note = notes[list.currentIndex];
        switch (event.key) {
        case Qt.Key_Up:
            list.decrementCurrentIndex();
            return true;
        case Qt.Key_Down:
            list.incrementCurrentIndex();
            return true;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            openNote(list.currentIndex);
            return true;
        case Qt.Key_Delete:
            // At the end of the search text, Delete is for the chosen note.
            if (!note || search.cursorPosition < search.text.length)
                return false;
            backend.remove(note.file);
            return true;
        case Qt.Key_P:
            if (!note || !(event.modifiers & Qt.ControlModifier))
                return false;
            backend.togglePin(note.file);
            return true;
        }
        return false;
    }

    function editorKey(event, plain) {
        if (event.matches(StandardKey.Paste))
            return backend.pastePicture();
        if (!plain)
            return false;
        switch (event.key) {
        case Qt.Key_Return:
        case Qt.Key_Enter:
            return editor.selectionStart === editor.selectionEnd && !(event.modifiers & Qt.ShiftModifier) && format("enter");
        case Qt.Key_Tab:
            return format("indent");
        case Qt.Key_Backtab:
            format("outdent");
            return true;
        }
        // The menus open at the start of a word.
        if (["/", ":"].includes(event.text) && /^\s?$/.test(editor.getText(editor.cursorPosition - 1, editor.cursorPosition))) {
            slashSign = event.text;
            slashFrom = editor.selectionStart;
        }
        return false;
    }

    function slashKey(event) {
        switch (event.key) {
        case Qt.Key_Escape:
            slashFrom = -1;
            return true;
        case Qt.Key_Tab:
            slashMenu.chosen(slashMenu.shown[slashMenu.current].index);
            return true;
        case Qt.Key_Up:
        case Qt.Key_Down:
        case Qt.Key_Return:
        case Qt.Key_Enter:
            return slashMenu.handleKey(event);
        }
        return false; // What is typed goes into the note and filters the menu.
    }

    // Shows, filters or closes the "/" or ":" menu after the text or the cursor changed.
    function followSlash() {
        if (slashFrom < 0)
            return;
        const open = editor.cursorPosition > slashFrom && editor.getText(slashFrom, slashFrom + 1) === slashSign && (slashSign === "/" ? /^[\w ]*$/ : /^\w*$/).test(slashWord);
        if (!open) {
            slashFrom = -1;
            return;
        }
        if (slashSign === ":") {
            // Two letters, so that ":D" and a list after a colon stay as they are.
            const found = slashWord.length < 2 ? [] : backend.emoji(slashWord);
            slashMenu.visible = false;
            if (found.length > 0)
                slashMenu.open(found.map(emoji => ({
                            id: emoji.text,
                            title: emoji.text + "  " + emoji.name,
                            icon: "emoji",
                            keys: ""
                        })), "");
            return;
        }
        if (!slashMenu.visible)
            slashMenu.open(formats, "");
        slashMenu.filter = slashWord;
        slashMenu.current = 0;
        if (slashMenu.shown.length === 0)
            slashFrom = -1;
    }

    function applyStyle() {
        backend.setStyle(Tokens.muted, Tokens.focus, Tokens.fill, textSize);
    }

    title: "Daylayer Notes"
    width: Preferences.notesWidth
    height: Preferences.notesHeight
    minimumWidth: 380
    minimumHeight: 320
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    visible: false

    onSlashFromChanged: if (slashFrom < 0)
        slashMenu.visible = false
    onVisibleChanged: {
        if (visible) {
            browse(false);
            return;
        }
        actionsMenu.visible = false;
        slashFrom = -1;
        Preferences.notesWidth = width;
        Preferences.notesHeight = height;
    }
    Component.onCompleted: {
        backend.attach(editor.textDocument);
        applyStyle();
    }
    onTextSizeChanged: applyStyle()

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
        function onLoaded(text: string, keepCursor: bool) {
            const at = editor.cursorPosition;
            root.slashFrom = -1;
            editor.clear(); // Undo does not go back into another note.
            editor.text = text;
            editor.cursorPosition = keepCursor ? Math.min(at, editor.length) : editor.length;
        }
        function onInsertWanted(text: string) {
            editor.remove(editor.selectionStart, editor.selectionEnd);
            editor.insert(editor.cursorPosition, text);
        }

        target: root.backend
    }

    Rectangle {
        anchors.fill: parent
        radius: Tokens.radiusTransient
        color: Tokens.surface
        border.color: Tokens.border
    }

    // The head moves the window.
    Item {
        id: head

        width: parent.width
        height: 44

        MouseArea {
            anchors.fill: parent
            onPressed: root.startSystemMove()
        }
        Row {
            id: headLeft

            x: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter

            IconButton {
                icon: "back"
                enabled: root.backend.canGoBack
                label: qsTr("Back (Ctrl+[)")
                activeFocusOnTab: false
                onActivated: root.backend.back()
            }
            IconButton {
                icon: "chevron"
                enabled: root.backend.canGoForward
                label: qsTr("Forward (Ctrl+])")
                activeFocusOnTab: false
                onActivated: root.backend.forward()
            }
        }
        Text {
            anchors.left: headLeft.right
            anchors.right: headRight.left
            anchors.margins: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            horizontalAlignment: Text.AlignHCenter
            text: root.browsing ? qsTr("All notes") : root.backend.title || qsTr("New note")
            color: Tokens.muted
            font.pointSize: Tokens.textHint
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            textFormat: Text.PlainText
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
        Row {
            id: headRight

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter

            IconButton {
                icon: "star"
                enabled: root.backend.file !== ""
                checked: root.backend.pinned
                filledIcon: checked
                label: root.backend.pinned ? qsTr("Unpin (Ctrl+Shift+P)") : qsTr("Pin (Ctrl+Shift+P)")
                activeFocusOnTab: false
                onActivated: root.run("pin")
            }
            IconButton {
                icon: "search"
                checked: root.browsing
                label: qsTr("All notes (Ctrl+P)")
                activeFocusOnTab: false
                onActivated: root.run("browse")
            }
            IconButton {
                icon: "plus"
                label: qsTr("New note (Ctrl+N)")
                activeFocusOnTab: false
                onActivated: root.run("new")
            }
            IconButton {
                icon: "close"
                label: qsTr("Close (Esc)")
                activeFocusOnTab: false
                onActivated: root.backend.hide()
            }
        }
    }

    // The note.
    Flickable {
        id: page

        // Keeps the cursor in view while typing.
        function follow(r) {
            const top = r.y + editor.y, bottom = top + r.height;
            if (contentY > top)
                contentY = top;
            else if (contentY + height < bottom)
                contentY = bottom - height;
        }

        visible: !root.browsing
        anchors.top: head.bottom
        anchors.bottom: pictures.visible ? pictures.top : bar.top
        anchors.bottomMargin: Tokens.padSmall
        width: parent.width
        contentHeight: editor.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        TextEdit {
            id: editor

            x: Tokens.padLarge
            width: page.width - 2 * x
            height: Math.max(page.height, contentHeight)
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.Wrap
            color: Tokens.text
            selectionColor: Tokens.focus
            selectedTextColor: Tokens.surface
            selectByMouse: true
            persistentSelection: true
            font.pointSize: root.textSize
            Accessible.role: Accessible.EditableText
            Accessible.name: qsTr("Note")
            Accessible.description: qsTr("Markdown. Ctrl+K lists the actions, Ctrl+P all notes, / the formats, Escape closes.")
            onTextChanged: {
                root.backend.edited();
                root.followSlash();
            }
            onCursorPositionChanged: root.followSlash()
            onCursorRectangleChanged: page.follow(cursorRectangle)
            Keys.onPressed: event => {
                event.accepted = root.handleKey(event);
            }

            // Moves the list item beside it, with what is under it (NOT-071). Keys: Alt+Up, Alt+Down.
            MouseArea {
                id: grip

                property int line: -1 // Where the item at the pointer starts, or -1.
                property int target: -1 // Before which line it goes, or -1.
                readonly property rect at: line < 0 ? Qt.rect(0, 0, 0, 0) : editor.positionToRectangle(line)

                x: -editor.x
                width: editor.x
                height: parent.height
                hoverEnabled: true
                preventStealing: true
                cursorShape: line < 0 ? Qt.ArrowCursor : (pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor)
                onPositionChanged: event => {
                    const place = event.y > editor.contentHeight ? editor.length : editor.positionAt(0, event.y);
                    if (pressed)
                        target = line < 0 ? -1 : place;
                    else
                        line = event.y > editor.contentHeight ? -1 : root.backend.listItemAt(place);
                }
                onExited: if (!pressed)
                    line = -1
                onReleased: {
                    const from = line, to = target;
                    line = target = -1;
                    if (from >= 0 && to >= 0)
                        root.moveItem(from, to);
                }
                onCanceled: line = target = -1

                Icon {
                    visible: grip.line >= 0
                    x: (parent.width - width) / 2
                    y: grip.at.y + (grip.at.height - height) / 2
                    width: 14
                    height: 14
                    name: "bullets"
                    color: Tokens.muted
                }
                Rectangle {
                    visible: grip.target >= 0
                    x: parent.width
                    y: visible ? editor.positionToRectangle(grip.target).y - 1 : 0
                    width: editor.width
                    height: 2
                    radius: 1
                    color: Tokens.focus
                }
            }
            TapHandler {
                acceptedModifiers: Qt.ControlModifier
                onTapped: point => root.backend.openLink(editor.positionAt(point.position.x, point.position.y))
            }
            Text {
                visible: editor.length === 0
                text: qsTr("Write something, or / for formats")
                color: Tokens.muted
                font: editor.font
                Accessible.ignored: true
            }
        }
    }

    // Picture files dropped on the note.
    DropArea {
        anchors.fill: page
        enabled: page.visible
        onEntered: drag => drag.accepted = drag.hasUrls
        onDropped: drop => {
            const at = mapToItem(editor, drop.x, drop.y);
            editor.cursorPosition = editor.positionAt(at.x, at.y);
            if (root.backend.addPictures(drop.urls))
                drop.accept(Qt.CopyAction);
        }
    }

    // The note's pictures, from this computer only.
    ListView {
        id: pictures

        visible: !root.browsing && count > 0
        anchors.bottom: bar.top
        anchors.bottomMargin: Tokens.padSmall
        x: Tokens.padLarge
        width: parent.width - 2 * x
        height: 88
        orientation: ListView.Horizontal
        spacing: Tokens.padSmall
        clip: true
        model: root.backend.images
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Pictures in the note")

        delegate: Rectangle {
            id: picture

            required property url modelData

            width: thumbnail.status === Image.Ready ? Math.max(44, Math.min(200, height * thumbnail.implicitWidth / thumbnail.implicitHeight)) : height
            height: ListView.view.height
            radius: Tokens.radiusControl
            color: Tokens.elevated
            border.color: Tokens.border
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Open the picture %1").arg(decodeURIComponent(modelData.toString().split("/").pop()))
            Accessible.onPressAction: root.backend.openFile(modelData)

            Image {
                id: thumbnail

                anchors.fill: parent
                anchors.margins: 4
                source: picture.modelData
                sourceSize.height: 2 * picture.height
                fillMode: Image.PreserveAspectFit
                asynchronous: true
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.backend.openFile(picture.modelData)
            }
        }
    }

    Pill {
        id: bar

        visible: !root.browsing
        anchors.bottom: foot.top
        x: Tokens.padSmall
        width: parent.width - 2 * x

        Row {
            id: barRow

            anchors.centerIn: parent

            Repeater {
                model: root.formats.filter(format => root.barFormats.includes(format.id)).sort((a, b) => root.barFormats.indexOf(a.id) - root.barFormats.indexOf(b.id))

                IconButton {
                    required property var modelData

                    width: Math.floor((bar.width - 2 * Tokens.padSmall) / root.barFormats.length)
                    height: 30
                    radius: height / 2
                    icon: modelData.icon
                    label: (modelData.id === "heading2" ? qsTr("Heading") : modelData.title) + " (" + modelData.keys + ")"
                    activeFocusOnTab: false
                    onActivated: root.run(modelData.id)
                }
            }
        }
    }

    // All notes.
    Item {
        visible: root.browsing
        anchors.top: head.bottom
        anchors.bottom: foot.top
        x: Tokens.padSmall
        width: parent.width - 2 * x

        TextInput {
            id: search

            x: Tokens.padSmall
            width: parent.width - 2 * x
            height: 36
            verticalAlignment: TextInput.AlignVCenter
            color: Tokens.text
            selectionColor: Tokens.focus
            selectedTextColor: Tokens.surface
            font.pointSize: Tokens.textBody + 1.5
            clip: true
            Accessible.role: Accessible.EditableText
            Accessible.name: qsTr("Search notes")
            Accessible.description: qsTr("Arrows choose, Enter opens, Delete moves the note to the trash, Escape goes back.")
            onTextChanged: list.currentIndex = 0
            Keys.onPressed: event => {
                event.accepted = root.handleKey(event);
            }

            Text {
                anchors.fill: parent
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
            anchors.centerIn: parent
            text: search.text === "" ? qsTr("No notes yet") : qsTr("Nothing found")
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
        ListView {
            id: list

            anchors.top: search.bottom
            anchors.topMargin: Tokens.space
            anchors.bottom: parent.bottom
            width: parent.width
            clip: true
            spacing: 2
            model: root.notes
            highlightMoveDuration: 0
            boundsBehavior: Flickable.StopAtBounds
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Notes")

            delegate: Rectangle {
                id: entry

                required property var modelData
                required property int index

                width: ListView.view.width
                height: 52
                radius: Tokens.radiusControl
                color: ListView.isCurrentItem ? Tokens.selected : "transparent"
                Accessible.role: Accessible.ListItem
                Accessible.name: modelData.title
                Accessible.description: entryDetails.text
                Accessible.selected: ListView.isCurrentItem

                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onPositionChanged: list.currentIndex = entry.index
                    onClicked: root.openNote(entry.index)
                }
                Column {
                    x: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    width: entryButtons.x - x - Tokens.padSmall
                    spacing: 2

                    Text {
                        width: parent.width
                        text: entry.modelData.title
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                        font.weight: Font.Medium
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                    }
                    Text {
                        id: entryDetails

                        width: parent.width
                        text: [entry.modelData.pin > 0 ? "Ctrl+" + entry.modelData.pin : "", entry.modelData.details, entry.modelData.excerpt].filter(part => part !== "").join("  ·  ")
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                    }
                }
                // On the chosen note only, besides the star of a pinned one.
                Row {
                    id: entryButtons

                    x: parent.width - width - Tokens.space
                    anchors.verticalCenter: parent.verticalCenter

                    IconButton {
                        opacity: entry.ListView.isCurrentItem || checked ? 1 : 0
                        icon: "star"
                        checked: entry.modelData.pin > 0
                        filledIcon: checked
                        label: checked ? qsTr("Unpin") : qsTr("Pin")
                        activeFocusOnTab: false
                        onActivated: root.backend.togglePin(entry.modelData.file)
                    }
                    IconButton {
                        opacity: entry.ListView.isCurrentItem ? 1 : 0
                        icon: "trash"
                        label: qsTr("Move to the trash (Delete)")
                        activeFocusOnTab: false
                        onActivated: root.backend.remove(entry.modelData.file)
                    }
                }
            }
        }
    }

    // What happened, or how long the note is; then the main keys.
    Item {
        id: foot

        anchors.bottom: parent.bottom
        width: parent.width
        height: 52

        Pill {
            x: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(footText.implicitWidth + 2 * Tokens.padMedium, keys.x - 2 * Tokens.padSmall)

            Text {
                id: footText

                x: Tokens.padMedium
                width: parent.width - 2 * x
                height: parent.height
                verticalAlignment: Text.AlignVCenter
                text: {
                    if (root.backend.message !== "")
                        return root.backend.message;
                    if (root.browsing)
                        return root.notes.length === 1 ? qsTr("1 note") : qsTr("%1 notes").arg(root.notes.length);
                    const words = root.backend.words === 1 ? qsTr("1 word") : qsTr("%1 words").arg(root.backend.words);
                    const characters = root.backend.characters === 1 ? qsTr("1 character") : qsTr("%1 characters").arg(root.backend.characters);
                    return words + "  ·  " + characters;
                }
                color: root.backend.message !== "" ? Tokens.text : Tokens.muted
                font.pointSize: Tokens.textHint
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                textFormat: Text.PlainText
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }
        Pill {
            id: keys

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            width: keysRow.implicitWidth + 2 * Tokens.space

            Row {
                id: keysRow

                anchors.centerIn: parent

                FooterAction {
                    visible: root.browsing
                    text: qsTr("Open")
                    keys: "↵"
                    onActivated: root.openNote(list.currentIndex)
                }
                FooterAction {
                    visible: root.browsing
                    quiet: true
                    text: qsTr("Back")
                    keys: "Esc"
                    onActivated: root.browse(false)
                }
                FooterAction {
                    visible: !root.browsing
                    quiet: true
                    text: qsTr("Actions")
                    keys: "Ctrl+K"
                    onActivated: root.openActions()
                }
            }
        }
    }

    // A click beside an open menu closes it.
    MouseArea {
        visible: actionsMenu.visible || slashMenu.visible
        anchors.fill: parent
        onPressed: {
            actionsMenu.visible = false;
            root.slashFrom = -1;
        }
    }
    PaletteActions {
        id: actionsMenu

        anchors.right: parent.right
        anchors.rightMargin: Tokens.padSmall
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Tokens.padSmall
        ownKeys: true
        mostHeight: root.height - 2 * Tokens.padMedium
        onChosen: index => {
            visible = false;
            root.run(actions[index].id);
        }
    }
    PaletteActions {
        id: slashMenu

        readonly property point below: visible ? page.mapToItem(null, editor.x + editor.cursorRectangle.x, editor.cursorRectangle.y + editor.cursorRectangle.height - page.contentY) : Qt.point(0, 0)

        x: Math.max(Tokens.padSmall, Math.min(root.width - width - Tokens.padSmall, below.x))
        y: below.y + height + Tokens.padSmall <= root.height ? below.y + Tokens.space : Math.max(Tokens.padSmall, below.y - editor.cursorRectangle.height - height - Tokens.space)
        searchable: false
        ownKeys: true
        mostHeight: 5 * 36
        onChosen: index => {
            const id = actions[index].id;
            editor.remove(root.slashFrom, editor.cursorPosition);
            root.slashFrom = -1;
            if (root.slashSign === ":")
                editor.insert(editor.cursorPosition, id);
            else
                root.run(id);
        }
    }

    // The edges and corners resize the window, as it has no frame.
    Repeater {
        model: [Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge, Qt.BottomEdge, Qt.LeftEdge | Qt.TopEdge, Qt.RightEdge | Qt.BottomEdge, Qt.RightEdge | Qt.TopEdge, Qt.LeftEdge | Qt.BottomEdge]

        MouseArea {
            required property int modelData
            readonly property bool sideways: (modelData & (Qt.LeftEdge | Qt.RightEdge)) !== 0
            readonly property bool upright: (modelData & (Qt.TopEdge | Qt.BottomEdge)) !== 0
            readonly property int grip: sideways && upright ? 12 : 5

            x: modelData & Qt.RightEdge ? root.width - grip : 0
            y: modelData & Qt.BottomEdge ? root.height - grip : 0
            width: sideways ? grip : root.width
            height: upright ? grip : root.height
            cursorShape: !upright ? Qt.SizeHorCursor : (!sideways ? Qt.SizeVerCursor : ([Qt.LeftEdge | Qt.TopEdge, Qt.RightEdge | Qt.BottomEdge].includes(modelData) ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor))
            onPressed: root.startSystemResize(modelData)
        }
    }
}
