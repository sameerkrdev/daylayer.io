# CMD — Command palette and launcher

**Status:** in progress; its features are extensions that are turned on one by one ([ADR 0012](../adr/0012-features-as-extensions.md)); every P0 and most P1 requirements built, checked offscreen on 2026-12-11, not hand-tested. Partial: CMD-007 and CMD-015 need the optional GNOME companion for all copied text and for switching windows. Emoji skin tones (CMD-012) and quick links with named blanks (CMD-018) added on 2026-12-22, and CMD-030 to CMD-034 the same day, unit tested where they have logic, not hand-tested. Calculator and translate gaps against Raycast (CMD-035 to CMD-045) added on 2026-12-22: the phrases are unit tested; the palette rows, the settings and the online lookups (MyMemory, Coinbase) are not tested by hand. Quit, hide and restart an app, copying its name or path, and its leftover files (CMD-046 to CMD-049) added the same day; the leftovers search is unit tested, the companion actions are not tested by hand. Not started: CMD-025 to CMD-027 and CMD-029; scripts stand in for CMD-026. See [progress](../09-progress.md#command-palette--2026-12-11). **References:** Raycast, Vicinae, PowerToys Command Palette/Run. [Raycast features and links, one by one](../18-launcher-research.md#core-features). See [competitors](../03-competitors.md) for source links.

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
| CMD-030 | P1 | quick link arguments with defaults, and snippet placeholders in quick links |
| CMD-031 | P1 | Quick links page: edit, duplicate, tags, copy the name, leave a link out of the search |
| CMD-032 | P1 | import and export quick links as JSON |
| CMD-033 | P1 | open a quick link with an app chosen for it |
| CMD-034 | P1 | a quick link opened without words takes the selected or copied text; the copied address fills in a new one |
| CMD-035 | P1 | Colours: hex, RGB, HSL, HSV, HWB, CMYK, LAB, LCH and OKLCH both ways; lighten, darken, saturate, mix, invert, complement, grey, opacity; WCAG contrast check |
| CMD-036 | P1 | Money phrases: tip, discount, tax or VAT, splitting a bill, compound interest, percentage change and share |
| CMD-037 | P1 | More maths: min, max, sum, average, gcd, lcm, cot, sec, csc, hyperbolic functions, "square root of", fractions, any number base from 2 to 36 |
| CMD-038 | P1 | Week numbers ("what week is it", "week 44 2026", "week of 25 dec"), workdays until a date, "now" |
| CMD-039 | P1 | Time zone differences ("diff paris", "time difference london tokyo") and "time in 4 hours in sf" |
| CMD-040 | P1 | Durations: timespans ("145 min to timespan"), workdays and workweeks, hours between two times, transfer time ("1 TB at 100 Mbps") |
| CMD-041 | P2 | CSS sizes: pixels to the rem as a setting, pixels at a given ppi |
| CMD-042 | P1 | Answer actions: copy as shown, copy the question and answer, put the answer in the search bar, swap units or currencies, get new rates |
| CMD-043 | P1 | Calculator history: pin and remove past answers; pins are saved |
| CMD-044 | P1 | Inline translation ("hello in german", "translate … from … to …") through MyMemory on Enter, with default languages, swap and copy the original |
| CMD-045 | P2 | Crypto prices from Coinbase on Enter ("1 btc in usd") and amounts such as "usd1k", "10k usd" |
| CMD-046 | P1 | Quit, force quit and hide an app from its row (companion) |
| CMD-047 | P1 | Restart an app from its row: quit it and start it again once it has quit (companion) |
| CMD-048 | P1 | Copy an app's name or the path of its `.desktop` file |
| CMD-049 | P1 | Leftover files of an app: its folders in `~/.config`, `~/.cache`, `~/.local/share`, `~/.local/state` and `~/.var/app` with the exact name of its id or program, each or all moved to the trash after asking |

## User experience and implementation

Index desktop entries and user-approved files with SQLite FTS5, prioritize exact/alias matches and recency, cancel stale search tasks; safe expression parser; command registry and OS launcher. Use xdg-open or equivalent with structured arguments. No hidden shell execution. Browser import explicit, read-only; running-window integration conditional.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## What can be typed

| Typed | Result |
|---|---|
| `12% of 80`, `10 km in miles`, `time in tokyo`, `#356ac3` | An answer, copied with Enter |
| `20 usd in eur`, `usd1k in inr`, `1 btc in usd` | An offer to download today's rates or prices; the answer after that |
| `rgb(53 106 195)`, `oklch(0.6 0.15 250)`, `contrast #777 on #fff`, `mix #f00 and #00f` | Every colour format, a mixed colour, or a WCAG contrast ratio |
| `15% tip on 80`, `20% off 80`, `80 + 20% vat`, `1000 at 5% for 10 years`, `40 to 50 as %` | A money answer |
| `max(3, 8)`, `1.75 as fraction`, `255 to base 7`, `square root of 16` | The value |
| `what week is it`, `week 44 2026`, `workdays until 31 dec`, `9:00 to 17:30` | A week, a count of workdays, hours between times |
| `diff paris`, `time in 4 hours in sf`, `145 min to timespan`, `1 TB at 100 Mbps` | A time difference, a time, a length of time |
| `hello in german`, `translate hallo from german to english` | An offer to translate; the translation after that |
| `timer 10 min tea`, `remind me at 17:30 to call`, `alarm 7:15` | A desktop notification at that time |
| `sha256 hello`, `upper hello`, `password 24`, `uuid`, `2d6` | The changed or made text |
| `!yt lofi`, `?? anything` | A search on one of 95 sites or your own, or on the web |
| `ask why is the sky blue` | An answer from Claude or Ollama, if installed |
| `weather delhi`, `define serendipity` | An offer to look it up |
| `todo buy milk`, `note an idea` | A line in the to-do list or in `Daylayer notes.md` |
| `> command`, `~/`, `/` | A command, or a folder |

## Own sites, shortcuts and short names

- **Sites:** Settings, Web, Sites to search. Letters, an address and how the site takes the words: a parameter (`?q=words`), the path (`/words`), or no search of its own (the search engine looks only there). `{query}` in the address works too.
- **Shortcuts:** Settings, Shortcuts, or Ctrl+K on a command. A combination works at once while the palette is open. For everywhere, Daylayer asks the GlobalShortcuts portal again with the longer list; GNOME shows its own dialog. Not tested on a real desktop.
- **Short names:** the same places.

## Network use

The palette goes online only after the user chooses a row that says so: currency rates (ecb.europa.eu), crypto prices (api.coinbase.com, no account), weather (open-meteo.com), a word's meaning (dictionaryapi.dev), a translation (MyMemory, api.mymemory.translated.net, no key; the text goes there). Pinned calculator answers are saved in `daylayer.conf`; the rest of the calculator history stays in memory. Asking Claude sends the question, or the selected text, to Anthropic through the user's own `claude` program, started without tools. Web searches hand an address to the browser. To search with "the browser's own" engine, Daylayer reads that setting from a Chromium browser's profile; it reads nothing else there, and only when a search is started.

Limits: an app or browser that Daylayer starts itself (a browser other than the default, or "Open with...") may show "is ready" instead of coming to the front, because GNOME gives it no activation token. Selected text is read when the page opens, if the desktop offers it.

## Acceptance tests

Open launcher with supported shortcut or desktop entry; search app and tool; execute in keyboard-only flow; show a meaningful empty state; malformed expression cannot execute code; no blocking index scan; unsupported global shortcut has setup guide.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
