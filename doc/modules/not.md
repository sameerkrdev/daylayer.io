# NOT — Notepad, notebooks, tasks and widgets

**Status:** Not started, apart from palette commands: "note" adds to one Markdown file, "todo" keeps a list, and reminders (NOT-001 in part, NOT-025). **References:** Windows Notepad, Notion, Todoist, Sticky Notes by johanan, Conky, [Raycast Notes](https://www.raycast.com/core-features/notes). See [competitors](../03-competitors.md) for source links.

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
| NOT-030 | P1 | Pomodoro timer |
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

## User experience and implementation

Qt text editor/QTextDocument plus structured note block model; store note IDs, revisions and attachments; atomic draft recovery, source file overwrite only explicit save. Sticky window edits same note. On Wayland no guaranteed desktop layer or all-workspace placement; board fallback. Scheduler for reminders only when process active or supported OS service, communicate missed reminders.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Open text file without overwriting on autosave; kill app and restore unsaved tab; edit note from widget and notebook, same data; keyboard search; export Markdown with attachments; unsupported widget pin behavior explicit.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
