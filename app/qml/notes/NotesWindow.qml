// SPDX-License-Identifier: GPL-3.0-or-later
// The notes window (see notes.h) in two sizes: the full one with all pages at its side, tabs and a
// line at the foot, and the small one that stays over other windows. This file has the keys, the
// menus and what holds the parts together; the parts are in NotesSidebar, NotesTabs, NoteEditor,
// NotesFind, NotesStatus and NotesQuestion.
// Ctrl+K lists every action with its keys. The text keeps the keyboard, but in the list of pages.
// GNOME finds the window by its title to keep it over the others, so the title is not translated.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property NotesBackend backend
    readonly property NoteViewBackend view: backend.view
    readonly property bool compact: Preferences.notesCompact // Notes::raise() reads it.
    property bool browsing: false // The small window shows all pages.
    property bool maximised: false
    property bool switching: false // Between the two sizes: nothing to remember.
    property int slashFrom: -1 // Where the sign of the open menu at the cursor is.
    property string slashSign: "/" // Or ":" for emoji, or "[[" for a page.
    property int leftLink: -1 // The "[[" whose menu was closed with Escape.
    property var menuRun: null // What the open menu does with the chosen id.
    property point menuPlace: Qt.point(-1, -1) // Where the menu is; at the foot when it is negative.
    readonly property string slashWord: slashFrom >= 0 && editor.text.cursorPosition >= slashFrom + slashSign.length ? editor.text.getText(slashFrom + slashSign.length, editor.text.cursorPosition) : ""
    readonly property bool sidebarShown: !compact && Preferences.notesSidebar
    readonly property bool isPage: editor.isPage
    // What the bar, the "/" menu and the keys do; ids are those of core::formatNote().
    readonly property var formats: [
        {
            id: "plain",
            title: qsTr("Text"),
            details: qsTr("A plain paragraph"),
            section: qsTr("Basic"),
            icon: "text",
            keys: "Ctrl+Alt+0"
        },
        {
            id: "heading1",
            title: qsTr("Heading 1"),
            details: qsTr("The largest"),
            section: qsTr("Basic"),
            icon: "heading",
            keys: "Ctrl+Alt+1"
        },
        {
            id: "heading2",
            title: qsTr("Heading 2"),
            details: qsTr("For a part of the page"),
            section: qsTr("Basic"),
            icon: "heading",
            keys: "Ctrl+Alt+2"
        },
        {
            id: "heading3",
            title: qsTr("Heading 3"),
            details: qsTr("For a part of a part"),
            section: qsTr("Basic"),
            icon: "heading",
            keys: "Ctrl+Alt+3"
        },
        {
            id: "tasks",
            title: qsTr("Task list"),
            details: qsTr("Boxes to tick off"),
            section: qsTr("Basic"),
            icon: "tasks",
            keys: "Ctrl+Alt+9"
        },
        {
            id: "bullets",
            title: qsTr("List"),
            details: qsTr("With a point before each line"),
            section: qsTr("Basic"),
            icon: "bullets",
            keys: "Ctrl+Alt+8"
        },
        {
            id: "numbers",
            title: qsTr("Numbered list"),
            details: qsTr("Counts by itself"),
            section: qsTr("Basic"),
            icon: "numbers",
            keys: "Ctrl+Alt+7"
        },
        {
            id: "quote",
            title: qsTr("Quote"),
            details: qsTr("What someone said or wrote"),
            section: qsTr("Basic"),
            icon: "quote",
            keys: "Ctrl+Alt+Q"
        },
        {
            id: "callout-note",
            title: qsTr("Note box"),
            details: qsTr("Something to keep in mind"),
            section: qsTr("Boxes"),
            icon: "info",
            keys: ""
        },
        {
            id: "callout-tip",
            title: qsTr("Tip box"),
            details: qsTr("Something that helps, in green"),
            section: qsTr("Boxes"),
            icon: "check",
            keys: ""
        },
        {
            id: "callout-warning",
            title: qsTr("Warning box"),
            details: qsTr("Something to watch out for, in amber"),
            section: qsTr("Boxes"),
            icon: "bell",
            keys: ""
        },
        {
            id: "codeBlock",
            title: qsTr("Code block"),
            details: qsTr("With the colours of its language"),
            section: qsTr("Boxes"),
            icon: "code",
            keys: "Ctrl+Alt+C"
        },
        {
            id: "table",
            title: qsTr("Table"),
            details: qsTr("Tab goes from cell to cell"),
            section: qsTr("Insert"),
            icon: "grid",
            keys: ""
        },
        {
            id: "rule",
            title: qsTr("Divider"),
            details: qsTr("A line across the page"),
            section: qsTr("Insert"),
            icon: "minus",
            keys: ""
        },
        {
            id: "picture",
            title: qsTr("Picture…"),
            details: qsTr("From this computer"),
            section: qsTr("Insert"),
            icon: "image",
            keys: ""
        },
        {
            id: "inside",
            title: qsTr("Page inside this one"),
            details: qsTr("Makes it and puts its link here"),
            section: qsTr("Insert"),
            icon: "note",
            keys: ""
        },
        {
            id: "pageLink",
            title: qsTr("Link to a page"),
            details: qsTr("Or type [["),
            section: qsTr("Insert"),
            icon: "link",
            keys: ""
        },
        {
            id: "date",
            title: qsTr("Today's date"),
            details: new Date().toLocaleDateString(Qt.locale(), Locale.LongFormat),
            section: qsTr("Insert"),
            icon: "calendar",
            keys: ""
        },
        {
            id: "due",
            title: qsTr("Due date"),
            details: qsTr("Such as @2026-12-24, at the end of a task"),
            section: qsTr("Insert"),
            icon: "calendar",
            keys: ""
        },
        {
            id: "remind",
            title: qsTr("Reminder…"),
            details: qsTr("A notification about this line"),
            section: qsTr("Insert"),
            icon: "bell",
            keys: ""
        },
        {
            id: "bold",
            title: qsTr("Bold"),
            section: qsTr("Words"),
            icon: "bold",
            keys: "Ctrl+B"
        },
        {
            id: "italic",
            title: qsTr("Italic"),
            section: qsTr("Words"),
            icon: "italic",
            keys: "Ctrl+I"
        },
        {
            id: "strike",
            title: qsTr("Strikethrough"),
            section: qsTr("Words"),
            icon: "strike",
            keys: "Ctrl+Shift+X"
        },
        {
            id: "code",
            title: qsTr("Code"),
            section: qsTr("Words"),
            icon: "code",
            keys: "Ctrl+E"
        },
        {
            id: "link",
            title: qsTr("Link"),
            section: qsTr("Words"),
            icon: "link",
            keys: "Ctrl+L"
        }
    ]
    readonly property var barFormats: ["heading2", "bold", "italic", "strike", "code", "link", "bullets", "numbers", "tasks", "quote"]
    readonly property var turnFormats: ["plain", "heading1", "heading2", "heading3", "tasks", "bullets", "numbers", "quote", "callout-note", "callout-tip", "callout-warning", "codeBlock"]
    // Every action, for Ctrl+K and the keys. Those whose last word is false do nothing here.
    readonly property var actions: {
        const list = [];
        const add = (id, title, icon, keys, section, fits) => {
            if (fits !== false)
                list.push({
                    id,
                    title,
                    icon,
                    keys,
                    section,
                    confirm: id === "delete" // Drawn in red.
                });
        };
        add("new", qsTr("New page"), "plus", "Ctrl+N", qsTr("Pages"));
        add("newType", qsTr("New page of a type…"), "layers", "Ctrl+Shift+N", qsTr("Pages"));
        add("browse", qsTr("All pages"), "search", "Ctrl+P", qsTr("Pages"));
        add("today", qsTr("Today's page"), "calendar", "Ctrl+D", qsTr("Pages"));
        add("pin", backend.pinned ? qsTr("Unpin") : qsTr("Pin"), "star", "Ctrl+Shift+P", qsTr("Pages"), backend.file !== "");
        add("rename", qsTr("Rename…"), "pen", "F2", qsTr("Pages"), backend.file !== "");
        add("icon", qsTr("Icon of the page…"), "emoji", "", qsTr("Pages"), isPage && backend.path === "");
        add("type", qsTr("Turn into another type…"), "swap", "", qsTr("Pages"), backend.path === "");
        add("lock", backend.look.locked ? qsTr("Allow changes") : qsTr("Lock against changes"), "check", "", qsTr("Pages"));
        add("open", qsTr("Open a file…"), "folder", "Ctrl+O", qsTr("Files and tabs"));
        add("save", qsTr("Save"), "check", "Ctrl+S", qsTr("Files and tabs"));
        add("saveAs", qsTr("Save as…"), "folder", "Ctrl+Shift+S", qsTr("Files and tabs"));
        add("close", qsTr("Close the tab"), "close", "Ctrl+W", qsTr("Files and tabs"));
        add("reopen", qsTr("Open the closed tab again"), "undo", "Ctrl+Shift+T", qsTr("Files and tabs"));
        add("nextTab", qsTr("Next tab"), "forward", "Ctrl+Tab", qsTr("Files and tabs"));
        add("previousTab", qsTr("Tab before"), "backward", "Ctrl+Shift+Tab", qsTr("Files and tabs"));
        add("find", qsTr("Find"), "search", "Ctrl+F", qsTr("Text"));
        add("replace", qsTr("Find and replace"), "swap", "Ctrl+H", qsTr("Text"), !backend.locked);
        add("findNext", qsTr("Next find"), "chevron", "F3", qsTr("Text"));
        add("findBack", qsTr("Find before"), "back", "Shift+F3", qsTr("Text"));
        add("line", qsTr("Go to a line…"), "numbers", "Ctrl+G", qsTr("Text"));
        add("contents", qsTr("Table of contents…"), "bullets", "Ctrl+Shift+O", qsTr("Text"), isPage);
        add("fold", qsTr("Hide or show what is under this line"), "chevron", "Ctrl+.", qsTr("Text"), isPage);
        add("foldAll", qsTr("Hide what is under every heading"), "layers", "", qsTr("Text"), isPage);
        add("unfoldAll", qsTr("Show everything"), "layers", "", qsTr("Text"), isPage);
        add("time", qsTr("Time and date"), "timer", "F5", qsTr("Text"), !backend.locked);
        add("toggleTask", qsTr("Tick the task"), "check", "Ctrl+Enter", qsTr("Text"), isPage);
        add("block", qsTr("Actions for this block…"), "bullets", "Ctrl+Shift+K", qsTr("Text"), isPage);
        add("lineUp", qsTr("Move the line up"), "forward", "Alt+Up", qsTr("Text"));
        add("lineDown", qsTr("Move the line down"), "backward", "Alt+Down", qsTr("Text"));
        add("comment", qsTr("Make the lines a comment"), "code", "Ctrl+/", qsTr("Code"), backend.kind === "code");
        add("json-format", qsTr("One value in each line"), "code", "Ctrl+Shift+F", qsTr("JSON"), backend.kind === "json");
        add("json-minify", qsTr("Without spaces"), "code", "", qsTr("JSON"), backend.kind === "json");
        add("json-sort", qsTr("Sort the names"), "code", "", qsTr("JSON"), backend.kind === "json");
        if (isPage)
            list.push(...formats.map(format => Object.assign({}, format, {
                    section: qsTr("Blocks and words")
                })));
        add("full", compact ? qsTr("Full window") : qsTr("Small window over the others"), "fullscreen", "F11", qsTr("Look"));
        add("sidebar", qsTr("Show or hide the list of pages"), "sidebar", "Ctrl+\\", qsTr("Look"), !compact);
        add("preview", editor.previewing ? qsTr("Without the preview") : qsTr("Preview"), "monitor", "Ctrl+Shift+M", qsTr("Look"), isPage);
        add("signs", Preferences.notesSigns ? qsTr("Hide the Markdown signs") : qsTr("Show the Markdown signs"), "heading", "", qsTr("Look"), isPage);
        add("wide", backend.look.wide ? qsTr("Lines as wide as they read well") : qsTr("Lines as wide as the window"), "width", "", qsTr("Look"), isPage && !compact);
        add("small", backend.look.small ? qsTr("Normal text on this page") : qsTr("Small text on this page"), "text", "", qsTr("Look"));
        add("font", qsTr("Font of this page…"), "text", "", qsTr("Look"), !editor.isCode);
        add("wrap", Preferences.notesWrap ? qsTr("Long lines go on to the right") : qsTr("Wrap long lines"), "width", "Alt+Z", qsTr("Look"), !isPage);
        add("larger", qsTr("Larger text"), "plus", "Ctrl++", qsTr("Look"));
        add("smaller", qsTr("Smaller text"), "minus", "Ctrl+-", qsTr("Look"));
        add("normal", qsTr("Normal text size"), "text", "Ctrl+0", qsTr("Look"));
        add("copy-md", isPage ? qsTr("Copy as Markdown") : qsTr("Copy all"), "clipboard", "Ctrl+Shift+C", qsTr("Copies"));
        add("copy-html", qsTr("Copy as HTML"), "clipboard", "", qsTr("Copies"));
        add("copy-txt", qsTr("Copy as plain text"), "clipboard", "", qsTr("Copies"), isPage);
        add("copy-slide", qsTr("Copy the slide at the cursor as a picture"), "image", "", qsTr("Copies"), isPage);
        add("export-md", isPage ? qsTr("Save a copy in Downloads: Markdown") : qsTr("Save a copy in Downloads"), "folder", "", qsTr("Copies"));
        add("export-html", qsTr("Save a copy in Downloads: HTML"), "folder", "", qsTr("Copies"));
        add("export-txt", qsTr("Save a copy in Downloads: plain text"), "folder", "", qsTr("Copies"), isPage);
        add("folder", qsTr("Show in the folder"), "folder", "", qsTr("Copies"));
        add("delete", qsTr("Move to the trash"), "trash", "Ctrl+Shift+Delete", qsTr("Pages"), backend.file !== "");
        return list;
    }

    function zoom(percent: int): void {
        Preferences.notesZoom = Math.max(60, Math.min(300, percent));
    }

    // Runs an action by its id.
    function run(id: string): void {
        const text = editor.text, part = id.split("-");
        const tab = backend.tab, count = backend.tabs.length;
        browsing = false;
        editor.focusText();
        switch (id) {
        case "new":
            backend.create();
            break;
        case "newType":
            openTypes(Qt.point(-1, -1), "");
            break;
        case "pin":
            backend.togglePin(backend.file);
            break;
        case "today":
            backend.openToday();
            break;
        case "rename":
            backend.askRename(backend.file);
            break;
        case "icon":
            openIcons("");
            break;
        case "type":
            openTurnInto();
            break;
        case "lock":
            backend.setLook("locked", !backend.look.locked);
            break;
        case "open":
            backend.openOther();
            break;
        case "save":
            backend.save();
            break;
        case "saveAs":
            backend.saveAs();
            break;
        case "close":
            backend.closeTab(tab);
            break;
        case "reopen":
            backend.reopenTab();
            break;
        case "nextTab":
            backend.chooseTab((tab + 1) % count);
            break;
        case "previousTab":
            backend.chooseTab((tab + count - 1) % count);
            break;
        case "find":
            finder.open(text.selectedText, finder.visible && finder.replacing);
            break;
        case "replace":
            finder.open(text.selectedText, true);
            break;
        case "findNext":
        case "findBack":
            finder.go(id === "findBack");
            break;
        case "line":
            openLines();
            break;
        case "contents":
            openMenu(view.headings().map(heading => ({
                        id: heading.at.toString(),
                        title: "    ".repeat(heading.level - 1) + heading.title,
                        icon: "heading",
                        keys: ""
                    })), qsTr("Table of contents"), at => editor.goTo(parseInt(at)));
            break;
        case "fold":
            view.toggleFold(text.cursorPosition);
            break;
        case "foldAll":
        case "unfoldAll":
            view.foldAll(id === "foldAll");
            break;
        case "time":
            editor.insert(new Date().toLocaleString(Qt.locale(), Locale.ShortFormat));
            break;
        case "block":
            openBlock(text.cursorPosition, editor.cursorPlace());
            break;
        case "full":
            switchSize();
            break;
        case "sidebar":
            Preferences.notesSidebar = !Preferences.notesSidebar;
            break;
        case "preview":
            editor.previewing = !editor.previewing;
            break;
        case "signs":
            Preferences.notesSigns = !Preferences.notesSigns;
            break;
        case "wrap":
            Preferences.notesWrap = !Preferences.notesWrap;
            break;
        case "wide":
        case "small":
            backend.setLook(id, !backend.look[id]);
            break;
        case "font":
            openMenu([["default", qsTr("As everywhere")], ["serif", qsTr("With serifs")], ["mono", qsTr("All letters as wide")]].map(font => ({
                        id: font[0],
                        title: font[1],
                        icon: backend.look.font === font[0] ? "check" : "text",
                        keys: ""
                    })), qsTr("Font of this page"), font => backend.setLook("font", font));
            break;
        case "folder":
            backend.showInFolder();
            break;
        case "delete":
            backend.askRemove(backend.file);
            break;
        case "picture":
            backend.choosePicture();
            break;
        case "inside":
            backend.createInside();
            break;
        case "pageLink":
            editor.insert("[[");
            break;
        case "date":
            editor.insert(new Date().toLocaleDateString(Qt.locale(), Locale.LongFormat));
            break;
        case "due":
            editor.insert("@" + Qt.formatDate(new Date(), "yyyy-MM-dd"));
            break;
        case "remind":
            backend.remind(text.cursorPosition);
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
        case "copy-slide":
            backend.copySlide(text.cursorPosition);
            break;
        default:
            if (part[0] === "copy")
                backend.copyAs(part[1]);
            else if (part[0] === "export")
                backend.exportAs(part[1]);
            else
                editor.format(id);
        }
    }

    // The full window has all pages at its side; in the small one they take its place.
    function browse(on: bool): void {
        browsing = on && compact;
        if (!on) {
            editor.focusText();
            return;
        }
        if (!compact)
            Preferences.notesSidebar = true;
        sidebar.start();
    }
    function switchSize(): void {
        keepSize();
        Preferences.notesCompact = !Preferences.notesCompact;
    }
    function keepSize(): void {
        if (maximised || switching)
            return;
        if (compact) {
            Preferences.notesWidth = width;
            Preferences.notesHeight = height;
        } else {
            Preferences.notesFullWidth = width;
            Preferences.notesFullHeight = height;
        }
    }
    function takeSize(): void {
        width = compact ? Preferences.notesWidth : Preferences.notesFullWidth;
        height = compact ? Preferences.notesHeight : Preferences.notesFullHeight;
    }
    function maximise(): void {
        if (compact)
            return;
        keepSize();
        if (maximised)
            showNormal();
        else
            showMaximized();
    }

    // A menu whose entries have an id each, at a place in the window or at its foot. A menu may
    // open the next one.
    function openMenu(list: var, name: string, act: var, place: var): void {
        slashFrom = -1;
        menuRun = act;
        menuPlace = place ?? Qt.point(-1, -1);
        menu.open(list, name);
    }
    function openTypes(place: point, stem: string): void {
        openMenu(backend.types(), qsTr("New page"), type => backend.create(type, stem), place);
    }
    function openTurnInto(): void {
        openMenu(backend.types().filter(type => !type.id.startsWith("template-") && !type.id.startsWith("note-")), qsTr("Turn into"), type => backend.turnInto(type));
    }
    function openIcons(word: string): void {
        const none = [
            {
                id: "",
                title: qsTr("No icon"),
                icon: "close",
                keys: ""
            }
        ];
        openMenu(none.concat(backend.emoji(word, 2000).map(emoji => ({
                    id: emoji.text,
                    title: emoji.text + "  " + emoji.name,
                    icon: "emoji",
                    keys: ""
                }))), qsTr("Icon of the page"), icon => backend.setIcon(icon));
    }
    function openLines(): void {
        lineBox.visible = true;
    }
    function openBlock(position: int, place: point): void {
        const entry = (id, title, icon, section) => ({
                    id,
                    title,
                    icon,
                    section,
                    keys: ""
                });
        const turn = formats.filter(format => turnFormats.includes(format.id)).map(format => entry("turn:" + format.id, format.title, format.icon, qsTr("Turn into")));
        openMenu([entry("duplicate", qsTr("Duplicate"), "duplicate", qsTr("Block")), entry("copy", qsTr("Copy"), "clipboard", qsTr("Block")), entry("up", qsTr("Move up"), "forward", qsTr("Block")), entry("down", qsTr("Move down"), "backward", qsTr("Block")), Object.assign(entry("delete", qsTr("Delete"), "trash", qsTr("Block")), {
                confirm: true
            })].concat(turn), qsTr("Block"), id => runBlock(id, position), place);
    }
    function runBlock(id: string, position: int): void {
        const block = view.blockAt(position);
        if (id === "copy") {
            view.copyBlock(position);
        } else if (id === "up") {
            if (block.x > 0)
                editor.select(view.moveBlock(position, view.blockAt(block.x - 1).x));
        } else if (id === "down") {
            if (block.y < editor.text.length)
                editor.select(view.moveBlock(position, Math.min(editor.text.length, view.blockAt(block.y + 1).y + 1)));
        } else if (id.startsWith("turn:")) {
            // A box changes its colour where it says what it is; other things as a whole.
            const start = id.startsWith("turn:callout") ? block.x : position;
            editor.select(view.format(id.slice(5), start, id.startsWith("turn:callout") ? block.y : start));
        } else {
            editor.select(view.format("block-" + id, position, position));
        }
    }

    // The action whose keys these are, such as "Ctrl+Shift+X"; "" when there is none.
    function actionFor(event): string {
        const names = ({});
        names[Qt.Key_Return] = names[Qt.Key_Enter] = "Enter";
        names[Qt.Key_Up] = "Up";
        names[Qt.Key_Down] = "Down";
        names[Qt.Key_Delete] = "Delete";
        names[Qt.Key_Plus] = names[Qt.Key_Equal] = "+";
        names[Qt.Key_Minus] = "-";
        names[Qt.Key_Slash] = "/";
        names[Qt.Key_Backslash] = "\\";
        names[Qt.Key_Period] = ".";
        names[Qt.Key_Tab] = names[Qt.Key_Backtab] = "Tab";
        names[Qt.Key_F2] = "F2";
        names[Qt.Key_F3] = "F3";
        names[Qt.Key_F5] = "F5";
        names[Qt.Key_F11] = "F11";
        const letter = event.key >= Qt.Key_0 && event.key <= Qt.Key_9 || event.key >= Qt.Key_A && event.key <= Qt.Key_Z;
        const key = names[event.key] ?? (letter ? String.fromCharCode(event.key) : "");
        const control = event.modifiers & Qt.ControlModifier;
        const alt = event.modifiers & Qt.AltModifier;
        if (key === "" || !(control || alt || /^F\d/.test(key)))
            return "";
        // These need Shift, or AltGr, on many keyboards.
        const shift = event.modifiers & Qt.ShiftModifier && !["+", "/", "\\"].includes(key);
        const keys = (control ? "Ctrl+" : "") + (alt ? "Alt+" : "") + (shift ? "Shift+" : "") + key;
        return actions.find(action => action.keys === keys)?.id ?? "";
    }

    // The keys of the text.
    function handleKey(event): bool {
        const plain = !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier));
        if (menuKey(event) || slashMenu.visible && plain && slashKey(event))
            return true;
        return windowKey(event) || editorKey(event, plain);
    }
    function menuKey(event): bool {
        return menu.visible && menu.handleKey(event);
    }
    // The keys that work wherever the keyboard is.
    function windowKey(event): bool {
        if (menuKey(event))
            return true;
        if (asked.visible || lineBox.visible)
            return false;
        const control = (event.modifiers & Qt.ControlModifier) !== 0;
        const id = actionFor(event);
        if (id === "browse") {
            browse(!browsing);
            return true;
        }
        if (id !== "") {
            run(id);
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
            openMenu(actions, backend.title, action => run(action));
            return true;
        }
        if (event.key === Qt.Key_Escape) {
            if (finder.visible)
                finder.closed();
            else
                backend.hide();
            return true;
        }
        return false;
    }
    function takeKeys(): void {
        if (browsing)
            sidebar.takeKeys();
        else
            editor.focusText();
    }

    function editorKey(event, plain: bool): bool {
        const text = editor.text, chosen = text.selectionStart !== text.selectionEnd;
        if (backend.locked)
            return false;
        if (event.matches(StandardKey.Paste))
            return editor.isPage && (editor.select(view.pasteLink(text.selectionStart, text.selectionEnd)) || backend.pastePicture());
        if (!plain)
            return false;
        switch (event.key) {
        case Qt.Key_Return:
        case Qt.Key_Enter:
            if ((!chosen || editor.isCode) && !(event.modifiers & Qt.ShiftModifier) && editor.format("enter"))
                return true;
            // Qt would put a sign of its own for Shift+Enter, which no file should have.
            editor.insert("\n");
            return true;
        case Qt.Key_Tab:
            return editor.format("indent");
        case Qt.Key_Backtab:
            editor.format("outdent");
            return true;
        case Qt.Key_Space:
            return !chosen && editor.isPage && editor.format("space");
        }
        // The menus open at the start of a word.
        if (editor.isPage && ["/", ":"].includes(event.text) && /^\s?$/.test(text.getText(text.cursorPosition - 1, text.cursorPosition))) {
            slashSign = event.text;
            slashFrom = text.selectionStart;
        }
        return false;
    }

    function slashKey(event): bool {
        switch (event.key) {
        case Qt.Key_Escape:
            leftLink = slashSign === "[[" ? slashFrom : -1;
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
        return false; // What is typed goes into the text and filters the menu.
    }

    // Shows, filters or closes the menu at the cursor after the text or the cursor changed.
    function followSlash(): void {
        if (slashFrom < 0)
            return;
        const text = editor.text, sign = slashFrom + slashSign.length;
        const words = ({
                "/": /^[\w ]*$/,
                ":": /^\w*$/
            })[slashSign] ?? /^[^\]\n]*$/;
        if (text.cursorPosition < sign || text.getText(slashFrom, sign) !== slashSign || !words.test(slashWord)) {
            slashFrom = -1;
            return;
        }
        if (slashSign === "/") {
            if (!slashMenu.visible)
                slashMenu.open(formats, "");
            slashMenu.filter = slashWord;
            slashMenu.current = 0;
            if (slashMenu.shown.length === 0)
                slashFrom = -1;
            return;
        }
        let found = [];
        if (slashSign === ":") {
            // Two letters, so that ":D" and a list after a colon stay as they are.
            found = slashWord.length < 2 ? [] : backend.emoji(slashWord).map(emoji => ({
                        id: emoji.text,
                        title: emoji.text + "  " + emoji.name,
                        icon: "emoji",
                        keys: ""
                    }));
        } else {
            found = backend.pagesFor(slashWord).map(page => ({
                        id: "[[" + page.name + "]]",
                        title: page.title,
                        icon: "note",
                        keys: ""
                    }));
        }
        slashMenu.visible = false;
        if (found.length > 0)
            slashMenu.open(found, "");
    }
    // "[[" starts the menu of pages, by typing only.
    function followText(): void {
        const at = view.linkStart(editor.text.cursorPosition);
        if (at < 0)
            leftLink = -1;
        else if (slashFrom < 0 && at !== leftLink && editor.text.activeFocus) {
            slashSign = "[[";
            slashFrom = at;
        }
        followSlash();
    }

    title: "Daylayer Notes"
    minimumWidth: compact ? 380 : 680
    minimumHeight: compact ? 320 : 420
    flags: compact ? Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint : Qt.Window | Qt.FramelessWindowHint
    color: "transparent"
    visible: false

    onSlashFromChanged: if (slashFrom < 0)
        slashMenu.visible = false
    // GNOME gives a window its size and its place over others when it is shown.
    onCompactChanged: {
        const shown = visible;
        switching = shown; // Until it is there again.
        browsing = false;
        if (maximised) {
            showNormal();
            visible = shown;
        }
        takeSize();
        if (shown)
            backend.showAgain();
    }
    onVisibilityChanged: if (visibility !== Window.Hidden)
        maximised = visibility === Window.Maximized
    onVisibleChanged: {
        if (visible) {
            switching = false;
            browse(false);
            return;
        }
        menu.visible = false;
        slashFrom = -1;
        keepSize();
    }
    Component.onCompleted: takeSize()

    Connections {
        function onLoaded() {
            root.slashFrom = -1;
            root.leftLink = -1;
            if (root.backend.kind !== "markdown" && !Preferences.notesSigns)
                editor.previewing = false;
            finder.search();
        }

        target: root.backend
    }

    // Keys that nothing inside took come here.
    Item {
        id: everything

        anchors.fill: parent
        Keys.onPressed: event => {
            event.accepted = root.windowKey(event);
        }

        Rectangle {
            anchors.fill: parent
            radius: root.maximised ? 0 : Tokens.radiusTransient
            color: Tokens.surface
            border.color: Tokens.border
        }
        Rectangle {
            visible: root.sidebarShown
            x: 1
            y: 1
            width: sidebar.width
            height: parent.height - 2
            radius: root.maximised ? 0 : Tokens.radiusTransient - 1
            color: Tokens.side
        }

        // The head moves the window.
        Item {
            id: head

            width: parent.width
            height: 44

            MouseArea {
                anchors.fill: parent
                onPressed: root.startSystemMove()
                onDoubleClicked: root.maximise()
            }
            Row {
                id: headLeft

                x: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter

                IconButton {
                    visible: !root.compact
                    icon: "sidebar"
                    checked: root.sidebarShown
                    label: qsTr("List of pages (Ctrl+\\)")
                    activeFocusOnTab: false
                    onActivated: root.run("sidebar")
                }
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
            NotesTabs {
                visible: !root.compact
                x: Math.max(headLeft.x + headLeft.width, root.sidebarShown ? sidebar.width : 0) + Tokens.space
                width: Math.max(0, headRight.x - x - 40) // Some room to take the window at.
                height: parent.height
                tabs: root.backend.tabs
                current: root.backend.tab
                onChosen: index => {
                    root.backend.chooseTab(index);
                    editor.focusText();
                }
                onClosed: index => root.backend.closeTab(index)
                onMoved: (from, to) => root.backend.moveTab(from, to)
            }
            Text {
                visible: root.compact
                anchors.left: headLeft.right
                anchors.right: headRight.left
                anchors.margins: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignHCenter
                text: root.browsing ? qsTr("All pages") : (root.backend.icon !== "" ? root.backend.icon + " " : "") + (root.backend.title || qsTr("New page")) + (root.backend.unsaved ? " •" : "")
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
                    visible: root.compact
                    icon: "search"
                    checked: root.browsing
                    label: qsTr("All pages (Ctrl+P)")
                    activeFocusOnTab: false
                    onActivated: root.browse(!root.browsing)
                }
                IconButton {
                    icon: "plus"
                    label: qsTr("New page (Ctrl+N)")
                    activeFocusOnTab: false
                    onActivated: root.run("new")
                }
                IconButton {
                    visible: !root.compact
                    icon: "layers"
                    label: qsTr("New page of a type (Ctrl+Shift+N)")
                    activeFocusOnTab: false
                    onActivated: root.openTypes(mapToItem(null, 0, height), "")
                }
                IconButton {
                    icon: "fullscreen"
                    label: root.compact ? qsTr("Full window (F11)") : qsTr("Small window over the others (F11)")
                    activeFocusOnTab: false
                    onActivated: root.switchSize()
                }
                IconButton {
                    icon: "close"
                    label: qsTr("Close (Esc)")
                    activeFocusOnTab: false
                    onActivated: root.backend.hide()
                }
            }
        }

        NotesSidebar {
            id: sidebar

            backend: root.backend
            visible: root.sidebarShown || root.browsing
            details: root.compact
            menuKey: root.menuKey
            anchors.top: head.bottom
            anchors.bottom: parent.bottom
            width: root.compact ? parent.width : Math.max(180, Math.min(420, Preferences.notesSidebarWidth))
            onOpened: (file, newTab) => {
                root.backend.open(file, newTab);
                root.browse(false);
            }
            onWentBack: root.browse(false)
            onCreateWanted: stem => {
                root.backend.create("page", stem);
                root.browse(false);
            }
            onTypesWanted: place => root.openTypes(place, "")
            onMenuWanted: (page, place) => {
                const isFile = (page.file ?? "") !== "", which = page.file || page.stem;
                const holds = !isFile || page.file.toLowerCase().endsWith(".md");
                const entry = (id, title, icon) => ({
                            id,
                            title,
                            icon,
                            keys: ""
                        });
                const list = (isFile ? [entry("open", qsTr("Open in a new tab"), "plus"), entry("pin", page.pin > 0 ? qsTr("Unpin") : qsTr("Pin"), "star")] : []).concat(holds ? [entry("inside", qsTr("New page inside"), "note")] : [], [entry("rename", qsTr("Rename…"), "pen"), entry("move", qsTr("Move to…"), "folder"), Object.assign(entry("delete", qsTr("Move to the trash"), "trash"), {
                        confirm: true
                    })]);
                root.openMenu(list, page.title, id => {
                    switch (id) {
                    case "open":
                        root.backend.open(page.file, true);
                        root.browse(false);
                        break;
                    case "pin":
                        root.backend.togglePin(page.file);
                        break;
                    case "inside":
                        root.backend.create("page", isFile ? page.file.slice(0, -3) : page.stem);
                        root.browse(false);
                        break;
                    case "rename":
                        root.backend.askRename(which);
                        break;
                    case "move":
                        root.openMenu([entry("", qsTr("To the top"), "layers")].concat(root.backend.find("").filter(other => other.file.toLowerCase().endsWith(".md") && other.file !== which).map(other => entry(other.file.slice(0, -3), other.title, "note"))), qsTr("Move %1 to").arg(page.title), stem => root.backend.movePage(which, stem), place);
                        break;
                    case "delete":
                        root.backend.askRemove(which);
                        break;
                    }
                }, place);
            }
        }
        // Between the list and the text: how wide the list is.
        MouseArea {
            visible: root.sidebarShown
            x: sidebar.width - 3
            y: head.height
            width: 6
            height: parent.height - y
            cursorShape: Qt.SplitHCursor
            onPositionChanged: event => {
                if (pressed)
                    Preferences.notesSidebarWidth = Math.max(180, Math.min(420, mapToItem(null, event.x, 0).x));
            }
        }

        Item {
            id: middle

            visible: !root.browsing
            anchors.top: head.bottom
            anchors.bottom: pictures.visible ? pictures.top : (bar.visible ? bar.top : status.top)
            anchors.bottomMargin: root.compact ? Tokens.padSmall : 0
            x: root.sidebarShown ? sidebar.width : 0
            width: parent.width - x - 1

            NotesFind {
                id: finder

                view: root.view
                start: editor.text.selectionStart
                end: editor.text.selectionEnd
                locked: root.backend.locked
                menuKey: root.menuKey
                x: Tokens.padSmall
                width: Math.min(560, parent.width - 2 * x)
                onChosen: (start, end) => editor.text.select(start, end)
                onReplaceWanted: words => editor.insert(words)
                onClosed: {
                    visible = false;
                    editor.focusText();
                }
            }
            NoteEditor {
                id: editor

                backend: root.backend
                compact: root.compact
                handleKey: root.handleKey
                barFormats: root.formats
                anchors.top: finder.visible ? finder.bottom : parent.top
                anchors.bottom: parent.bottom
                width: parent.width
                onEdited: root.followText()
                onCursorMoved: root.followSlash()
                onFormatWanted: id => root.run(id)
                onTypeWanted: type => {
                    root.backend.create(type);
                    focusText();
                }
                onTypesWanted: place => root.openTypes(place, "")
                onBlockMenuWanted: (position, place) => root.openBlock(position, place)
                onInsertWanted: position => {
                    const block = root.view.blockAt(position);
                    focusText();
                    text.cursorPosition = block.y;
                    insert(block.x === block.y ? "/" : "\n/");
                    root.slashSign = "/";
                    root.slashFrom = text.cursorPosition - 1;
                    root.followSlash();
                }
                onTurnMenuWanted: place => root.openMenu(root.formats.filter(format => root.turnFormats.includes(format.id)), qsTr("Turn into"), id => editor.format(id), place)
                onLanguageWanted: (position, place) => root.openMenu(root.backend.types().filter(type => type.id.startsWith("code-")).map(type => ({
                                id: type.id.slice(5),
                                title: type.title,
                                icon: "code",
                                keys: ""
                            })).concat([
                        {
                            id: "json",
                            title: "JSON",
                            icon: "code",
                            keys: ""
                        }
                    ]), qsTr("Language"), language => root.view.setCodeLanguage(position, language), place)
            }
            // Pictures go into the page and other files open in tabs.
            DropArea {
                anchors.fill: parent
                onEntered: drag => drag.accepted = drag.hasUrls
                onDropped: drop => {
                    const at = mapToItem(editor.text, drop.x, drop.y);
                    if (root.isPage)
                        editor.text.cursorPosition = editor.text.positionAt(at.x, at.y);
                    if (root.isPage && !root.backend.locked && root.backend.addPictures(drop.urls) || root.backend.openDropped(drop.urls))
                        drop.accept(Qt.CopyAction);
                }
            }
        }

        // The page's pictures that are inside its lines, from this computer only.
        ListView {
            id: pictures

            visible: !root.browsing && count > 0
            anchors.bottom: bar.visible ? bar.top : status.top
            anchors.bottomMargin: Tokens.padSmall
            x: middle.x + Tokens.padLarge
            width: middle.width - 2 * Tokens.padLarge
            height: 88
            orientation: ListView.Horizontal
            spacing: Tokens.padSmall
            clip: true
            model: root.backend.images
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Pictures on the page")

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

        // The small window has its formats at the foot, as there is little room beside the text.
        Pill {
            id: bar

            visible: root.compact && !root.browsing && root.isPage
            anchors.bottom: status.top
            x: Tokens.padSmall
            width: parent.width - 2 * x

            Row {
                anchors.centerIn: parent

                Repeater {
                    model: root.barFormats.map(id => root.formats.find(format => format.id === id))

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

        NotesStatus {
            id: status

            visible: !root.browsing
            backend: root.backend
            compact: root.compact
            anchors.bottom: parent.bottom
            x: middle.x
            width: middle.width
            onPlaceWanted: position => editor.goTo(position)
            onTypeWanted: if (root.backend.path === "")
                root.openTurnInto()
            onZoomWanted: root.zoom(100)
            onActionsWanted: root.openMenu(root.actions, root.backend.title, action => root.run(action))
            onLineWanted: root.openLines()
        }

        // Go to a line (Ctrl+G).
        NotesQuestion {
            id: lineBox

            z: 2
            visible: false
            anchors.fill: parent
            question: ({
                    title: qsTr("Go to line"),
                    text: qsTr("1 to %1").arg(root.view.lines),
                    input: root.view.line.toString(),
                    choices: [
                        {
                            id: "go",
                            title: qsTr("Go"),
                            danger: false
                        }
                    ]
                })
            onAnswered: (id, input) => {
                visible = false;
                const line = parseInt(input);
                editor.goTo(id === "go" && line > 0 ? root.view.lineStart(line) : -1);
            }
        }

        // A click beside an open menu closes it.
        MouseArea {
            z: 2
            visible: menu.visible || slashMenu.visible
            anchors.fill: parent
            onPressed: {
                menu.visible = false;
                root.slashFrom = -1;
            }
        }
        PaletteActions {
            id: menu

            z: 3
            x: root.menuPlace.x < 0 ? root.width - width - Tokens.padSmall : Math.max(Tokens.padSmall, Math.min(root.width - width - Tokens.padSmall, root.menuPlace.x))
            y: Math.max(Tokens.padSmall, Math.min(root.height - height - Tokens.padSmall, root.menuPlace.x < 0 ? root.height : root.menuPlace.y))
            ownKeys: true
            mostHeight: root.height - 2 * Tokens.padMedium
            onVisibleChanged: if (!visible)
                root.menuRun = null
            onChosen: index => {
                const id = actions[index].id, act = root.menuRun;
                visible = false;
                root.takeKeys();
                if (act)
                    act(id);
            }
        }
        PaletteActions {
            id: slashMenu

            readonly property point below: visible ? editor.cursorPlace() : Qt.point(0, 0)

            z: 3
            x: Math.max(Tokens.padSmall, Math.min(root.width - width - Tokens.padSmall, below.x))
            y: below.y + height + Tokens.padSmall <= root.height ? below.y + Tokens.space : Math.max(Tokens.padSmall, below.y - editor.text.cursorRectangle.height - height - Tokens.space)
            searchable: false
            ownKeys: true
            mostHeight: root.compact ? 210 : 320
            onChosen: index => {
                const id = actions[index].id, text = editor.text;
                // The "]]" that may be there already goes too.
                const after = root.slashSign === "[[" && text.getText(text.cursorPosition, text.cursorPosition + 2) === "]]" ? 2 : 0;
                text.remove(root.slashFrom, text.cursorPosition + after);
                root.slashFrom = -1;
                if (root.slashSign === "/")
                    root.run(id);
                else
                    editor.insert(id);
            }
        }
        NotesQuestion {
            id: asked

            z: 4
            anchors.fill: parent
            question: root.backend.question
            onAnswered: (id, input) => root.backend.answer(id, input)
            onVisibleChanged: if (!visible)
                root.takeKeys()
        }

        // The edges and corners resize the window, as it has no frame.
        Repeater {
            model: root.maximised ? [] : [Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge, Qt.BottomEdge, Qt.LeftEdge | Qt.TopEdge, Qt.RightEdge | Qt.BottomEdge, Qt.RightEdge | Qt.TopEdge, Qt.LeftEdge | Qt.BottomEdge]

            MouseArea {
                required property int modelData
                readonly property bool sideways: (modelData & (Qt.LeftEdge | Qt.RightEdge)) !== 0
                readonly property bool upright: (modelData & (Qt.TopEdge | Qt.BottomEdge)) !== 0
                readonly property int grip: sideways && upright ? 12 : 5

                z: 5
                x: modelData & Qt.RightEdge ? root.width - grip : 0
                y: modelData & Qt.BottomEdge ? root.height - grip : 0
                width: sideways ? grip : root.width
                height: upright ? grip : root.height
                cursorShape: !upright ? Qt.SizeHorCursor : (!sideways ? Qt.SizeVerCursor : ([Qt.LeftEdge | Qt.TopEdge, Qt.RightEdge | Qt.BottomEdge].includes(modelData) ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor))
                onPressed: root.startSystemResize(modelData)
            }
        }
    }
}
