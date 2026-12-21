# CMD — Command palette and launcher

**Status:** in progress; its features are extensions that are turned on one by one ([ADR 0012](../adr/0012-features-as-extensions.md)); every P0 and most P1 requirements built, checked offscreen on 2026-12-11, not hand-tested. Partial: CMD-007 and CMD-015 need the optional GNOME companion for all copied text and for switching windows. Emoji skin tones (CMD-012) and quick links with named blanks (CMD-018) added on 2026-12-22, unit tested where they have logic, not hand-tested. Not started: CMD-025 to CMD-027 and CMD-029; scripts stand in for CMD-026. See [progress](../09-progress.md#command-palette--2026-12-11). **References:** Raycast, Vicinae, PowerToys Command Palette/Run. [Raycast features and links, one by one](../18-launcher-research.md#core-features). See [competitors](../03-competitors.md) for source links.

One searchable keyboard-first entry point for all modules.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| CMD-001 | P0 | Application launcher |
| CMD-002 | P0 | global file/folder search within indexed grants |
| CMD-003 | P0 | search and launch any utility |
| CMD-004 | P0 | calculator with safe expression parser |
| CMD-005 | P0 | unit conversion |
| CMD-006 | P0 | custom terminal commands with preview |
| CMD-007 | P0 | clipboard search |
| CMD-008 | P0 | recent commands |
| CMD-009 | P0 | favorites |
| CMD-010 | P0 | keyboard navigation |
| CMD-011 | P0 | configurable shortcuts |
| CMD-012 | P1 | Emoji and symbol picker |
| CMD-013 | P1 | browser bookmark import with permission |
| CMD-014 | P1 | system settings search |
| CMD-015 | P1 | running application search where supported |
| CMD-016 | P1 | SSH shortcuts |
| CMD-017 | P1 | custom scripts |
| CMD-018 | P1 | quick links |
| CMD-019 | P1 | URL search |
| CMD-020 | P1 | fuzzy ranking |
| CMD-021 | P1 | action submenu |
| CMD-022 | P1 | alias and keyword management |
| CMD-023 | P1 | app launch arguments |
| CMD-024 | P1 | quick math history |
| CMD-025 | P2 | Semantic/AI search |
| CMD-026 | P2 | community modules |
| CMD-027 | P2 | extension SDK |
| CMD-028 | P2 | optional web search and local LLM actions |
| CMD-029 | P2 | Calendar: the next meeting, joining its call |

## User experience and implementation

Index desktop entries and user-approved files with SQLite FTS5, prioritize exact/alias matches and recency, cancel stale search tasks; safe expression parser; command registry and OS launcher. Use xdg-open or equivalent with structured arguments. No hidden shell execution. Browser import explicit, read-only; running-window integration conditional.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## What can be typed

| Typed | Result |
|---|---|
| `12% of 80`, `10 km in miles`, `time in tokyo`, `#356ac3` | An answer, copied with Enter |
| `20 usd in eur` | An offer to download today's rates; the answer after that |
| `timer 10 min tea`, `remind me at 17:30 to call`, `alarm 7:15` | A desktop notification at that time |
| `sha256 hello`, `upper hello`, `password 24`, `uuid`, `2d6` | The changed or made text |
| `!yt lofi`, `?? anything` | A search on one of 95 sites or your own, or on the web |
| `ask why is the sky blue` | An answer from Claude or Ollama, if installed |
| `weather delhi`, `define serendipity` | An offer to look it up |
| `todo buy milk`, `note an idea` | A line in the to-do list or in `Daylayer notes.md` |
| `> command`, `~/`, `/` | A command, or a folder |

## Own sites, shortcuts and short names

- **Sites:** Settings, Command palette, Sites to search. Letters, an address and how the site takes the words: a parameter (`?q=words`), the path (`/words`), or no search of its own (the search engine looks only there). `{query}` in the address works too.
- **Shortcuts:** Settings, Shortcuts, or Ctrl+K on a command. A combination works at once while the palette is open. For everywhere, Daylayer asks the GlobalShortcuts portal again with the longer list; GNOME shows its own dialog. Not tested on a real desktop.
- **Short names:** the same places.

## Network use

The palette goes online only after the user chooses a row that says so: currency rates (ecb.europa.eu), weather (open-meteo.com), a word's meaning (dictionaryapi.dev). Asking Claude sends the question, or the selected text, to Anthropic through the user's own `claude` program, started without tools. Web searches hand an address to the browser. To search with "the browser's own" engine, Daylayer reads that setting from a Chromium browser's profile; it reads nothing else there, and only when a search is started.

Limits: an app or browser that Daylayer starts itself (a browser other than the default, or "Open with...") may show "is ready" instead of coming to the front, because GNOME gives it no activation token. Selected text is read when the page opens, if the desktop offers it.

## Acceptance tests

Open launcher with supported shortcut or desktop entry; search app and tool; execute in keyboard-only flow; show a meaningful empty state; malformed expression cannot execute code; no blocking index scan; unsupported global shortcut has setup guide.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
