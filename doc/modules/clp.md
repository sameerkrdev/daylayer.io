# CLP — Clipboard, snippets and advanced paste

**Status:** Started as palette commands: a history of text and pictures with pin, pause, clear, a number and age limit, opt-in saving to a private folder and its own shortcut (2026-12-20, unit tested; pictures through the companion not tested); a picker window with clipboard, emoji and snippet tabs that types into the app through the companion (ADR 0015) and filters clips by kind (2026-12-22, rendered offscreen, not hand-tested); snippets; text tools. **References:** Windows Win+V, PowerToys Advanced Paste, CopyQ, Raycast, Espanso. Raycast [clipboard history](https://www.raycast.com/core-features/clipboard-history) and [snippets](https://www.raycast.com/core-features/snippets). See [competitors](../03-competitors.md) for source links.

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
| CLP-032 | P2 | automatic text expansion only supported environments |
| CLP-033 | P2 | optional opt-in sync using user-controlled backend, not mandatory |

## User experience and implementation

Clipboard sources are swappable: focused copy (Qt clipboard), Save Clipboard hotkey, ext-data-control watcher helper where the compositor advertises it, X11 watcher, and the optional GNOME companion extension ([ADR 0004](../adr/0004-gnome-companion-extension.md)). The capability panel shows which source is active. Preserve supported MIME variants with bounded sizes and content hashes. Without the companion, GNOME Wayland history covers focused copies, explicit saves and Daylayer's own artifacts. Store text in DB, media in bounded blob store; opt-in persistence; safe deterministic parsers; no blind synthetic paste.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Copy a text/image entry and retrieve it; pin survives eviction; disable history and verify no new persisted entries; oversized item handled; invalid JSON is non-destructive; GNOME no-extension limitation clearly displayed; sensitive data exclusions are best effort.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
