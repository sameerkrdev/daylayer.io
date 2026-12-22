# NOT — Notepad, notebooks, tasks and widgets

**Status:** NOT-080 to NOT-082 were built on 2026-12-22: unit tests pass, not tested by hand. Started. NOT-070 to NOT-073 were written on 2026-12-22 and are not tested by hand. The Notes extension (off at first, 2026-12-22) has NOT-050 to NOT-067: many Markdown notes in one window. Its text and file logic is unit tested and the window was rendered offscreen; not tested by hand, and staying over other windows needs the updated GNOME companion, which was not run. Also palette commands: "note" adds to one Markdown file, "todo" keeps a list, and reminders (NOT-025). The rest is not started. **References:** Windows Notepad, Notion, Todoist, Sticky Notes by johanan, Conky, [Raycast Notes](https://www.raycast.com/core-features/notes). See [competitors](../03-competitors.md) for source links.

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
| NOT-050 | P0 | one notes window that a command or its keys show and hide; it remembers its size and the last note, and stays over other windows where the desktop allows |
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

## Notes window

- **Folder.** `Daylayer Notes` in the user's Documents folder, not the XDG data folder: notes are the user's own documents, so file managers, backups, sync programs and other editors should find them, and they should stay when Daylayer is removed. Every `.md` file directly in the folder is a note, up to 4 MiB and in UTF-8; others are left out.
- **Names.** A new note is a file named after its date once it has text. It gets its first line as name when the user leaves it, once. Titles in lists are always the first line.
- **Saving.** At most a second after typing, on leaving the note, on closing and on quitting, with `QSaveFile`. Before each save the file is compared with what Daylayer last read. If it differs, it is copied to `<name> (conflict <date>).md` first; if that fails, nothing is written. A change in the few milliseconds between comparing and writing is not seen.
- **Editing.** Plain text in a `TextEdit`, styled by a `QSyntaxHighlighter` (`app/note_highlighter.cpp`). `core/notes/note_text.cpp` has the Markdown rules; it covers what the bar offers, not all of CommonMark. Tables are not styled.
- **Over other windows.** GNOME Wayland lets only its Shell extensions do that: the companion's `notes-above`. X11 takes Qt's flag. Elsewhere on Wayland, and without the companion, the user chooses it in the window's menu.
- **Pictures** show in a row under the text: PNG, JPEG, GIF, WebP and BMP files on this computer. Web pictures are never fetched.

## User experience and implementation

Qt text editor/QTextDocument plus structured note block model; store note IDs, revisions and attachments; atomic draft recovery, source file overwrite only explicit save. Sticky window edits same note. On Wayland no guaranteed desktop layer or all-workspace placement; board fallback. Scheduler for reminders only when process active or supported OS service, communicate missed reminders.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Open text file without overwriting on autosave; kill app and restore unsaved tab; edit note from widget and notebook, same data; keyboard search; export Markdown with attachments; unsupported widget pin behavior explicit.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
