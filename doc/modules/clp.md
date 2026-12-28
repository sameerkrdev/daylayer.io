# CLP — Clipboard, snippets and advanced paste

**Status:** Since 2026-12-28 clipboard history, emoji and snippets are pages of the palette, not a window of their own, and "Paste one after another" follows [ADR 0046](../adr/0046-pasting-one-after-another.md) (proposed, not tested); where this page says "picker", those pages are meant. What was run is in [progress](../09-progress.md). CLP-070 to CLP-074 were built on 2026-12-22: unit tests pass, not tested by hand. Moving an old history, reading it again after a restart, a locked keyring and a damaged file were run with GNOME Keyring in a private session. No real aText or TextExpander file was tried. Started as palette commands: a history of text and pictures with pin, pause, clear, a number and age limit, opt-in saving to a private folder and its own shortcut (2026-12-20, unit tested; pictures through the companion not tested); a picker window with clipboard, emoji and snippet tabs that types into the app through the companion (ADR 0015) and filters clips by kind (2026-12-22, rendered offscreen, not hand-tested); snippets; text tools. Raycast parity (2026-12-22, unit tested and rendered offscreen with stand-in data, not tested by hand): copied files as a kind (CLP-003), an actions menu (CLP-034), Enter as paste or copy (CLP-035), names (CLP-036), edit before paste (CLP-037), save as snippet (CLP-038), delete the last minutes, hour or day (CLP-039), paste one after another (CLP-040), the source app and per-app exclusions through the companion (CLP-041, CLP-027; the extension change takes effect after a logout, not tested live), a detail line (CLP-042), Pinned and Recent sections with Ctrl+1 to 9 (CLP-043), and for emoji frequently used first (CLP-044), pins (CLP-045), own words (CLP-046), a skin tone per emoji (CLP-047) and copying the name or code point (CLP-048). Snippets got keywords, pins, tags, editing, import and export (CLP-026, CLP-049 to CLP-053) and Raycast's dynamic placeholders (CLP-028) on 2026-12-22, unit tested where they have logic, not tested by hand. Auto-expansion while typing in other apps (CLP-032, [ADR 0023](../adr/0023-snippet-expansion.md)) and CLP-060 to CLP-067 built on 2026-12-22: the companion's part of the expansion ran in a headless GNOME Shell 50.1 with GTK 4 boxes, the logic is unit tested, the windows are rendered offscreen; nothing is tested by hand. Encryption of the saved history is not built: no library for it is linked ([parity](../21-raycast-parity.md#11-clipboard-history)). **References:** Windows Win+V, PowerToys Advanced Paste, CopyQ, Raycast, Espanso. Raycast [clipboard history](https://www.raycast.com/core-features/clipboard-history) and [snippets](https://www.raycast.com/core-features/snippets). See [competitors](../03-competitors.md) for source links.

A searchable, privacy-conscious history and transformation workspace.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| CLP-001 | P0 | Explicit Save Clipboard |
| CLP-002 | P0 | system-wide history only on supported backends |
| CLP-003 | P0 | text/images/files/links |
| CLP-004 | P0 | pin |
| CLP-005 | P0 | search |
| CLP-006 | P0 | deduplication |
| CLP-007 | P0 | plain-text paste/copy |
| CLP-008 | P0 | JSON formatting |
| CLP-009 | P0 | JSON↔YAML |
| CLP-010 | P0 | text case conversion |
| CLP-011 | P0 | strip formatting/whitespace |
| CLP-012 | P0 | snippets |
| CLP-013 | P0 | pause/clear history |
| CLP-014 | P0 | retention |
| CLP-015 | P0 | sensitive MIME exclusion where detectable |
| CLP-016 | P1 | Collections |
| CLP-017 | P1 | multi-select and concatenate |
| CLP-018 | P1 | code snippets |
| CLP-019 | P1 | Markdown/HTML conversion |
| CLP-020 | P1 | regex transform |
| CLP-021 | P1 | copy file path |
| CLP-022 | P1 | paste to text file |
| CLP-023 | P1 | QR encode/decode |
| CLP-024 | P1 | image-to-file |
| CLP-025 | P1 | per-type limits |
| CLP-026 | P1 | import/export |
| CLP-027 | P1 | exclusion rules where metadata available |
| CLP-028 | P1 | template variables and date insertion |
| CLP-029 | P1 | manual paste fallback |
| CLP-030 | P2 | AI rewrite/summarize/translate |
| CLP-031 | P2 | semantic search |
| CLP-032 | P2 | automatic text expansion in apps that report their text to the input method ([ADR 0023](../adr/0023-snippet-expansion.md)), off at first |
| CLP-033 | P2 | optional opt-in sync using user-controlled backend, not mandatory |
| CLP-034 | P1 | actions menu in the picker (Ctrl+K) for the chosen clip or emoji |
| CLP-035 | P1 | setting for what Enter does with a clip (paste or copy); Ctrl+Enter does the other |
| CLP-036 | P1 | give a clip a name (Ctrl+E), shown and searched |
| CLP-037 | P1 | edit a text clip, then paste it |
| CLP-038 | P1 | save a clip as a snippet from the picker |
| CLP-039 | P1 | delete the clips of the last 5 minutes, hour or 24 hours, or all but pinned, with a second Enter to confirm |
| CLP-040 | P1 | paste one after another: from the chosen clip to the newest, the next one chosen when the history opens again |
| CLP-041 | P1 | the app each clip came from, where the companion reports it |
| CLP-042 | P1 | detail line per clip: how long ago, characters, files or picture size, source app |
| CLP-043 | P1 | Pinned and Recent sections; Ctrl+1 to 9 pick one of the first nine (emoji too) |
| CLP-044 | P1 | emoji: frequently used group and search order by frecency (halves every 14 days) |
| CLP-045 | P1 | emoji: pin favourites to the top of the frequently used group |
| CLP-046 | P1 | emoji: the user's own search words per emoji |
| CLP-047 | P1 | emoji: another skin tone for one emoji from its actions, the global default kept |
| CLP-048 | P2 | emoji: copy the name or the Unicode code points |
| CLP-049 | P1 | snippet keyword separate from its name, which finds it first |
| CLP-050 | P1 | pin snippets to the top |
| CLP-051 | P1 | snippet tags, and a `#tag` filter |
| CLP-052 | P1 | edit, duplicate and copy a snippet; delete asks once more; Ctrl+1 to Ctrl+8 |
| CLP-053 | P1 | import snippets from Espanso (YAML) and Alfred (JSON) |
| CLP-060 | P1 | a form for snippets and quick links: a multi-line text box, placeholders coloured by valid or wrong, an Insert menu, and names and keywords checked |
| CLP-061 | P1 | keep the HTML and RTF of a copied text and give them back when it is copied; "Copy as plain text" and "Copy its HTML" |
| CLP-062 | P1 | the options of a snippet's argument as a list to choose from |
| CLP-063 | P1 | gather several clips with Shift+Enter and paste them together, one per line |
| CLP-064 | P2 | emails found under Links |
| CLP-065 | P2 | a link's page title from the browser's bookmarks on this computer |
| CLP-066 | P2 | setting: a used clip goes to the top |
| CLP-067 | P2 | setting: what Enter does with a snippet (paste or copy) |
| CLP-070 | P1 | import snippets from TextExpander (`.textexpander`, CSV) and aText (CSV) |
| CLP-071 | P2 | a library of ready snippets to add from |
| CLP-072 | P1 | the saved history is encrypted, with its key in the desktop's keyring ([ADR 0031](../adr/0031-encrypted-clipboard-history.md)) |
| CLP-073 | P1 | a plain history from before is encrypted and checked before the plain files go |
| CLP-074 | P1 | a missing key or keyring is explained; the history then stays in memory, and an unreadable one is never deleted |

## User experience and implementation

Clipboard sources are swappable: focused copy (Qt clipboard), Save Clipboard hotkey, ext-data-control watcher helper where the compositor advertises it, X11 watcher, and the optional GNOME companion extension ([ADR 0004](../adr/0004-gnome-companion-extension.md)). The capability panel shows which source is active. Preserve supported MIME variants with bounded sizes and content hashes. Without the companion, GNOME Wayland history covers focused copies, explicit saves and Daylayer's own artifacts. Store text in DB, media in bounded blob store; opt-in persistence; safe deterministic parsers; no blind synthetic paste.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Copy a text/image entry and retrieve it; pin survives eviction; disable history and verify no new persisted entries; oversized item handled; invalid JSON is non-destructive; GNOME no-extension limitation clearly displayed; sensitive data exclusions are best effort.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
