# NOT — Notepad, notebooks, tasks and widgets

**Status:** On 2027-01-02 sticky notes got an editor that never shows a sign of Markdown, and the Notes window tables with lines, underline, highlight and Notion's keys (NOT-142 to NOT-144); see [the log](../09-progress.md#sticky-notes-and-tables--2027-01-02). On 2027-01-01 the window got the approved layout with cards of linked files and **Use in…**; tried in a private GNOME. NOT-090 to NOT-111, with NOT-003 to NOT-005, NOT-007, NOT-009, NOT-019, NOT-020, NOT-022, NOT-024, NOT-028, NOT-034 and NOT-035, were written on 2026-12-22 as the new Notes window. Unit tests pass, and the window was run offscreen on 2026-12-22: line ends and encodings, a page changed by another program, a folder that cannot be written, and unsaved text after a restart. Not tested by hand. NOT-080 to NOT-082 were built on 2026-12-22: unit tests pass, not tested by hand. Started. NOT-070 to NOT-073 were written on 2026-12-22 and are not tested by hand. The Notes extension (off at first, 2026-12-22) has NOT-050 to NOT-067: many Markdown notes in one window. Its text and file logic is unit tested and the window was rendered offscreen; not tested by hand, and staying over other windows needs the updated GNOME companion, which was not run. Also palette commands: "note" adds to one Markdown file, "todo" keeps a list, and reminders (NOT-025). The rest is not started. **References:** Windows Notepad, Notion, Todoist, Sticky Notes by johanan, Conky, [Raycast Notes](https://www.raycast.com/core-features/notes). See [competitors](../03-competitors.md) for source links. NOT-120 to NOT-141, the widgets on the desktop, were written on 2026-12-22: not compiled and not tested by hand. NOT-080 to NOT-082 were built on 2026-12-22: unit tests pass, not tested by hand. Started. NOT-070 to NOT-073 were written on 2026-12-22 and are not tested by hand. The Notes extension (off at first, 2026-12-22) has NOT-050 to NOT-067: many Markdown notes in one window. Its text and file logic is unit tested and the window was rendered offscreen; not tested by hand, and staying over other windows needs the updated GNOME companion, which was not run. Also palette commands: "note" adds to one Markdown file, "todo" keeps a list, and reminders (NOT-025). The rest is not started. **References:** Windows Notepad, Notion, Todoist, Sticky Notes by johanan, Conky, [Raycast Notes](https://www.raycast.com/core-features/notes). See [competitors](../03-competitors.md) for source links.

Fast plain-text editor and lightweight structured local productivity system.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| NOT-001 | P0 | Quick notes |
| NOT-002 | P0 | plain text editor |
| NOT-003 | P0 | open/save/save-as |
| NOT-004 | P0 | tabs |
| NOT-005 | P0 | unsaved session recovery |
| NOT-006 | P0 | undo/redo |
| NOT-007 | P0 | find/replace |
| NOT-008 | P0 | word/line count |
| NOT-009 | P0 | Markdown preview |
| NOT-010 | P0 | checklists |
| NOT-011 | P0 | pinned notes |
| NOT-012 | P0 | searchable notes |
| NOT-013 | P0 | local storage |
| NOT-014 | P0 | sticky note widgets as own windows |
| NOT-015 | P0 | pastel colors |
| NOT-016 | P0 | show/hide board |
| NOT-017 | P0 | keyboard new note |
| NOT-018 | P0 | screenshot attachments |
| NOT-019 | P1 | Rich block editor with headings/lists/toggles/quote/code/table/image |
| NOT-020 | P1 | project folders |
| NOT-021 | P1 | tags |
| NOT-022 | P1 | code snippets and syntax highlight |
| NOT-023 | P1 | Markdown import/export |
| NOT-024 | P1 | backlinks and note links |
| NOT-025 | P1 | quick reminders |
| NOT-026 | P1 | due dates and recurring tasks |
| NOT-027 | P1 | daily agenda |
| NOT-028 | P1 | task filters and completion |
| NOT-029 | P1 | calendar view |
| NOT-030 | P1 | Pomodoro timer. Built on 2026-12-22 as rounds and breaks of focus time (SYS-054); not tested by hand |
| NOT-031 | P1 | notes revision history |
| NOT-032 | P1 | custom widget board with clock/CPU/GPU/RAM/network |
| NOT-033 | P1 | resize and position where supported |
| NOT-034 | P1 | autosave drafts separately from explicit file save |
| NOT-035 | P2 | Templates |
| NOT-036 | P2 | lightweight kanban/task views |
| NOT-037 | P2 | custom widgets |
| NOT-038 | P2 | local search embeddings |
| NOT-039 | P2 | optional dictation |
| NOT-040 | P2 | note-to-workflow links |
| NOT-041 | P2 | optional user-controlled backup/sync |
| NOT-042 | P2 | no full Notion database/collaboration parity promised |
| NOT-050 | P0 | one notes window that a command or its keys show and hide; it remembers its size and the last note, and stays over other windows if the user turns that on (off since 2026-12-27) and the desktop allows |
| NOT-051 | P0 | notes as Markdown files in a folder the user can choose; saved while typing, atomically; files changed elsewhere are read again and a conflict keeps both versions |
| NOT-052 | P0 | list of all notes, search in titles and texts |
| NOT-053 | P0 | pin up to nine notes, Ctrl+1 to Ctrl+9 open them |
| NOT-054 | P0 | delete to the desktop's trash |
| NOT-055 | P0 | Markdown styled while it is typed |
| NOT-056 | P0 | keys and a bar for headings, bold, italic, strikethrough, code, quotes, lists, tasks and links |
| NOT-057 | P1 | "/" menu with the formats |
| NOT-058 | P1 | lists go on with Enter, Tab moves items in and out, Alt+Up and Alt+Down move lines |
| NOT-059 | P0 | Ctrl+Enter ticks tasks |
| NOT-060 | P1 | word and character count |
| NOT-061 | P1 | text zoom |
| NOT-062 | P1 | copy and export as Markdown, HTML or plain text |
| NOT-063 | P0 | palette commands: show or hide, new note, search notes |
| NOT-064 | P1 | add selected or copied text to a note from the palette |
| NOT-065 | P1 | pictures of a note that are local files |
| NOT-066 | P1 | today's note |
| NOT-067 | P1 | back and forward between notes |
| NOT-070 | P1 | pictures pasted or dropped into a note |
| NOT-071 | P2 | moving a list item with what is under it by dragging |
| NOT-072 | P2 | ":" and two letters for an emoji |
| NOT-073 | P1 | recently deleted notes, from the desktop's trash, put back |
| NOT-080 | P2 | the part of a note between lines of `---` copied as a picture |
| NOT-081 | P2 | the next meeting in GNOME's top bar, through the companion; off at first |
| NOT-082 | P2 | its title there can be hidden |
| NOT-090 | P1 | Markdown's signs show only when the cursor touches them, faint; a setting shows them always |
| NOT-091 | P1 | types of pages: page, to-do list, Markdown, plain text, code and JSON; a page can be turned into another type |
| NOT-092 | P2 | an emoji as the icon of a page |
| NOT-093 | P1 | one window that looks the same at any size; a button and F11 fill the screen (until 2026-12-27 a small one with its own layout as well) |
| NOT-094 | P1 | a list of all pages at the side of the window, with search, pinned pages and the tree |
| NOT-095 | P2 | what is under a heading or list item can be folded away |
| NOT-096 | P2 | coloured note, tip and warning boxes, written as `> [!note]` |
| NOT-097 | P1 | a status line with line, column, words, characters, zoom, line ends, encoding and type |
| NOT-098 | P2 | a picture alone on its line shows there |
| NOT-099 | P1 | `daylayer notes <file>` opens any text file |
| NOT-100 | P0 | a file keeps its encoding and line ends, byte for byte where nothing changed |
| NOT-101 | P1 | tables: Tab and Shift+Tab go from cell to cell, Enter makes a row, and columns line up |
| NOT-102 | P1 | JSON: the first mistake with its line, one value a line, without spaces, names sorted; values stay as typed |
| NOT-103 | P1 | code: colours, line numbers, indentation, matching brackets, comments |
| NOT-104 | P1 | to-do lists: progress, all, open or done tasks, done ones below (a setting), due dates as `@2026-12-24` |
| NOT-105 | P2 | a handle beside each block to drag it, with a menu, and a "+" below it |
| NOT-106 | P2 | font, small text, full width and a lock for each page |
| NOT-107 | P2 | a copied address pasted on chosen words makes a link |
| NOT-108 | P2 | a bar over chosen words, with "Turn into" |
| NOT-109 | P2 | a table of contents to jump to a heading |
| NOT-110 | P1 | a preview of Markdown beside the text or in its place, which loads nothing |
| NOT-111 | P2 | today's date, a due date and a reminder from the "/" menu |
| NOT-120 | P1 | widgets on the desktop, above the wallpaper and its icons, below all windows; on every GNOME desktop or on one; off at first. Covers NOT-014, NOT-016 and NOT-032 |
| NOT-121 | P1 | edit mode: a gallery to drag from, moving on a light grid, sizes, removing; with the mouse or the keyboard |
| NOT-122 | P1 | the place of each widget for each set of screens, moved into sight when a screen is gone; lock, hide all, show above the windows for a moment |
| NOT-123 | P0 | sticky note: written in place, six paper colours (NOT-015), three sizes of text, undo |
| NOT-124 | P1 | bold, italic, underline, strike, tick boxes and lists in a sticky note, as Markdown |
| NOT-125 | P0 | each sticky note is a file under `Sticky/` in the notes folder; written at once and whole, and both versions kept when another program changed it |
| NOT-126 | P1 | clock with digits or hands, and the time in several cities |
| NOT-127 | P1 | month with the next events of the calendar |
| NOT-128 | P1 | calculator, with Daylayer's own arithmetic |
| NOT-129 | P1 | processor, memory, temperature and network as rings or graphs |
| NOT-130 | P1 | batteries of the computer and of wireless devices (UPower) |
| NOT-131 | P1 | weather of a place, only after one is typed |
| NOT-132 | P1 | what plays, with buttons (MPRIS) |
| NOT-133 | P1 | the tasks of one note, to tick off |
| NOT-134 | P1 | countdown to a date; timer and stopwatch that go on while the screen is locked |
| NOT-135 | P1 | focus time: start, what is left, end |
| NOT-136 | P1 | the last notes, and the last copied texts, to open or copy again |
| NOT-137 | P1 | disks and how long the computer has been on |
| NOT-138 | P2 | a line for the day, from Daylayer's own list or the user's |
| NOT-139 | P1 | apps and folders to open |
| NOT-140 | P2 | pictures of a folder, one after the other |
| NOT-141 | P2 | a card of an extension (AUT-033). With it, NOT-037 is covered for people who write one |
| NOT-142 | P0 | tables with lines and a head, in the Notes window and in a sticky note; rows and columns are added and deleted there |
| NOT-143 | P0 | formatting keys as in Notion, in both |
| NOT-144 | P0 | a sticky note looks the same while it is written: headings, lists, quotes, callouts, code, tables, pictures, links, underline and highlight, and never a sign |

## Widgets on the desktop

[ADR 0039](../adr/0039-widgets-on-the-desktop.md) has the design. `app/desktop/` has the list, the settings and the contents, the companion's `widgets.js` and `widgetViews.js` draw them. `noteView.js` is the sticky note, `richText.js` its Markdown, `noteKeys.js` its keys and `noteSync.js` what is saved.

- **Without the companion** nothing is shown, and the settings page says so with a button that turns it on. After an update GNOME needs one new login.
- **Power.** A widget that a window covers, or that is on another desktop, asks for nothing. A clock wakes GNOME once a minute, or once a second with seconds shown. There is no blur.
- **Keyboard.** `Show widgets above the windows` and `Edit widgets` are commands that take a shortcut. Tab goes through the widgets, arrow keys move one while editing, Shift and arrow keys resize it, Delete removes it, Escape ends it.
- **Not shown** in the small pictures of the overview.
- **Not in a backup:** the list of widgets. The sticky notes are files in the notes folder.

## Notes window

- **Folder.** `Daylayer Notes` in the user's Documents folder, not the XDG data folder: notes are the user's own documents, so file managers, backups, sync programs and other editors should find them, and they should stay when Daylayer is removed. Every `.md`, `.txt`, `.json` and code file in it is a page, also in folders, up to 4 MiB. Links that lead out of the folder are not followed. At most 10,000 files in 2,000 folders, 8 deep, are read.
- **Pages inside pages.** The pages inside `Trip.md` are the files in the folder `Trip` beside it. They move, get renamed and go to the trash together. `[[Packing]]` is a link to a page, by its path, its file name or its title. Renaming asks whether the links should follow; moving changes them by itself.
- **Types.** The type follows from the file's ending and its text: a Markdown file with a title at most and tasks besides is a to-do list. Only how a page is shown (type, font, width, lock) is kept in the settings, by its path. No text is ever kept there.
- **Names.** A new page is a file named after its date once it has text. It gets its first line as name when the user leaves it, once.
- **Saving pages.** At most a second after typing, on leaving the page, on closing and on quitting, with `QSaveFile`. Before each save the file is compared with what Daylayer last read. If it differs, it is copied to `<name> (conflict <date>).md` first; if that fails, nothing is written. A change in the few milliseconds between comparing and writing is not seen.
- **Other files** (any text file up to 4 MiB) save themselves like pages do, since 2026-12-27, but only while the file is as Daylayer last read it. If another program changed it, it is gone, it cannot be written, or its encoding lacks a character, the changes are kept in a private draft in `~/.local/share/daylayer/note-drafts`, also after a restart, until the user saves or drops them. If the file changed meanwhile, Daylayer asks which text to keep.
- **Encodings.** UTF-8 with or without a mark, UTF-16 with a mark, and Latin-1 for what is not valid UTF-8. New lines get the line end the file uses most. Files with zero bytes, or that would not come out the same when written again, are refused. A text with signs the editor cannot hold is shown but can only be read.
- **Editing.** Plain text in a `TextEdit`. `app/note_highlighter.cpp` styles it and makes signs tiny and clear, `app/note_view.cpp` finds what is drawn around it, and `app/qml/notes/NoteEditor.qml` draws that. The rules are in `core/notes/`; they cover what the menus offer, not all of CommonMark.
- **Over other windows.** GNOME Wayland lets only its Shell extensions do that: the companion's `notes-above`, only while **Keep the window over the others** is on. X11 takes Qt's flag. Elsewhere on Wayland, and without the companion, the user chooses it in the window's menu.
- **Pictures** of this computer show in the text when they are alone on their line, else in a row under it: PNG, JPEG, GIF, WebP and BMP. Web pictures are never fetched. Links open on Ctrl+click only, also in the preview.

Limits: undo does not reach over a change of tab, a renamed page or a change of its links. Table columns are lined up by characters, so wide signs such as Chinese ones are a little off. The trash of other drives is not listed. There is no printing (the build has no Qt Print Support), no entry in the desktop's "Open with" menu, no database views, no comments and no sync.

## User experience and implementation

Qt text editor/QTextDocument plus structured note block model; store note IDs, revisions and attachments; atomic draft recovery, source file overwrite only explicit save. Sticky window edits same note. On Wayland no guaranteed desktop layer or all-workspace placement; board fallback. Scheduler for reminders only when process active or supported OS service, communicate missed reminders.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Open text file without overwriting on autosave; kill app and restore unsaved tab; edit note from widget and notebook, same data; keyboard search; export Markdown with attachments; unsupported widget pin behavior explicit.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
