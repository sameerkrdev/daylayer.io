# CMD — Command palette and launcher

**Status:** Home, with one search over all tools, was built on 2027-01-01 and tried in a private GNOME. in progress; CMD-150 to CMD-158 (no CMD-154) were built on 2026-12-22: unit tests pass, not tested by hand; CMD-180 to CMD-186 (browser extension) were built on 2026-12-22 and run in a headless Microsoft Edge with a profile of its own (connecting, tabs, blocking, closing a tab, turning off), not by hand and not in Firefox; CMD-130 to CMD-148 were written on 2026-12-22 and are not tested by hand; its features are extensions that are turned on one by one ([ADR 0012](../adr/0012-features-as-extensions.md)); every P0 and most P1 requirements built, checked offscreen on 2026-12-11, not hand-tested. Partial: CMD-007 and CMD-015 need the optional GNOME companion for all copied text and for switching windows. Emoji skin tones (CMD-012) and quick links with named blanks (CMD-018) added on 2026-12-22, and CMD-030 to CMD-034 the same day, unit tested where they have logic, not hand-tested. Calculator and translate gaps against Raycast (CMD-035 to CMD-045) added on 2026-12-22: the phrases are unit tested; the palette rows, the settings and the online lookups (MyMemory, Coinbase) are not tested by hand. Quit, hide and restart an app, copying its name or path, and its leftover files (CMD-046 to CMD-049) added the same day; the leftovers search is unit tested, the companion actions are not tested by hand. The calendar (CMD-029, CMD-060 to CMD-067) and the cards (CMD-070 to CMD-076) added the same day: the logic is unit tested, reading and adding were checked against a separate Evolution data server and the palette rendered offscreen; not tested by hand or with an online account. Settings, backup, themes, palette keys and scripts (CMD-080 to CMD-104) added on 2026-12-22: unit tested where they have logic and rendered offscreen, not tested by hand. CMD-110 to CMD-127 added the same day: unit tested where they have logic and rendered offscreen, not tested by hand, and the companion part (CMD-118) needs a logout. Not started: CMD-025 to CMD-027; scripts stand in for CMD-026. See [progress](../09-progress.md#command-palette--2026-12-11). **References:** Raycast, Vicinae, PowerToys Command Palette/Run. [Raycast features and links, one by one](../18-launcher-research.md#core-features). See [competitors](../03-competitors.md) for source links.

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
| CMD-060 | P2 | Calendars GNOME already has, read through Evolution's data server, each with a switch |
| CMD-061 | P2 | Local `.ics` files as calendars, read only |
| CMD-062 | P2 | My schedule: the next meeting on top, then 60 days by day; search by title, place or person |
| CMD-063 | P2 | The next meeting on top of the empty palette shortly before it starts, with Enter to join |
| CMD-064 | P2 | Event actions: join, details, copy the link or details, open in the calendar app, email everyone invited |
| CMD-065 | P2 | A notification before a meeting, with Join; off at first |
| CMD-066 | P2 | New event from one line, handed to the calendar app or added to a calendar after a confirmation |
| CMD-067 | P2 | Copy my free times: the free hours of the next five weekdays |
| CMD-070 | P2 | Cards: a row of up to four above the empty palette, by keyboard and mouse, chosen and ordered in settings; off at first |
| CMD-071 | P2 | Card: next event |
| CMD-072 | P2 | Card: now playing (MPRIS), with play, pause, next and previous |
| CMD-073 | P2 | Card: focus time left |
| CMD-074 | P2 | Card: next timer or reminder |
| CMD-075 | P2 | Card: weather for a place the user names |
| CMD-076 | P2 | Card: the time in another city |
| CMD-080 | P1 | Backup: export everything to one file, by part; private parts only when ticked, with a warning; scripts by name only |
| CMD-081 | P1 | Restore: choose the parts, see what each would change first, a copy of the present state before it, undo from that copy |
| CMD-082 | P2 | Backups on a schedule to a chosen folder, keeping the last N of this computer; no private parts |
| CMD-083 | P2 | Lock a backup with a passphrase through GnuPG, when it is installed |
| CMD-084 | P2 | Colour themes, one for the light and one for the dark look, with built-in ones; Switch theme in the palette |
| CMD-085 | P2 | Theme editor with a live preview and a warning for contrast under 4.5:1 |
| CMD-086 | P2 | Import a theme from a file or JSON, strictly checked; export and copy as JSON |
| CMD-087 | P1 | Shortcuts page: filter by feature, with keys, without keys |
| CMD-088 | P2 | Suggested keys for commands used often |
| CMD-089 | P2 | Interface size: normal, large, larger |
| CMD-090 | P2 | About page: version, changelog, licences |
| CMD-091 | P2 | Keys as settings: Escape in the palette and the settings window, page keys, Emacs or Vim style list keys |
| CMD-092 | P2 | Turn off the question before deleting; quitting and emptying the trash still ask |
| CMD-093 | P2 | More folders to look for apps in |
| CMD-094 | P2 | Search sensitivity: exact, normal, loose |
| CMD-095 | P1 | Reorder favourites (Ctrl+Shift+Up and Down) |
| CMD-096 | P1 | Hide a command from its actions (Ctrl+Shift+D) |
| CMD-097 | P1 | Open a command's settings from its actions (Ctrl+Shift+,) |
| CMD-098 | P2 | Report a problem: opens the project's issue page, sends nothing |
| CMD-099 | P2 | Favourites as icons in the compact palette |
| CMD-100 | P1 | New script from a template |
| CMD-101 | P2 | Scripts: working folder, picture icons, dropdown arguments, more folders |
| CMD-102 | P2 | Scripts as fallback commands for any typed text |
| CMD-103 | P2 | Settings pages as palette commands (Themes, Keyboard shortcuts, Guide, Back up or restore, About) |
| CMD-104 | P2 | Past searches with Up on the empty field, in memory only |
| CMD-110 | P2 | Quick links: an emoji or letter as icon |
| CMD-111 | P2 | Quick links: pin to the top of the Quick links page |
| CMD-112 | P2 | Quick links: preview with the address, blanks, options and tags |
| CMD-113 | P1 | Quick links: "Fill in its fields..." asks for each blank, with its options as a list |
| CMD-114 | P1 | Translation window: the text and its translation below it, language pickers, swap, counts, copy and paste; goes online on Ctrl+Enter only |
| CMD-115 | P2 | Pairs of languages saved as commands ("Translate English to French") |
| CMD-116 | P2 | The language of a text guessed on this computer |
| CMD-117 | P1 | Decimal comma in the calculator, by language or setting, `1,234` staying a thousand |
| CMD-118 | P1 | Paste an answer into the app that was used last (Ctrl+Enter, companion, [ADR 0024](../adr/0024-typing-answers-and-translations.md)) |
| CMD-119 | P2 | Search the browsers' history, off at first; open tabs are CMD-181 |
| CMD-120 | P2 | AppImages in the folders of CMD-093 |
| CMD-122 | P2 | The last commands run with `>`, in memory |
| CMD-123 | P2 | The next hours in the weather |
| CMD-124 | P2 | A tip that suggests one set of keys for your own commands |
| CMD-125 | P2 | Emoji size, 6 to 12 columns |
| CMD-126 | P2 | Several emoji at once (Shift+Enter) |
| CMD-127 | P2 | Emoji found by their names in the computer's languages (15 languages from CLDR) |
| CMD-130 | P1 | Learning which result is meant by a typed word: counts only, on this computer, left out of backups, with a command that clears them |
| CMD-131 | P1 | Order of the fallbacks under a search, and turning one off |
| CMD-132 | P1 | Headings in the actions panel: Favourites, Configure, Manage |
| CMD-133 | P0 | Arguments typed beside the search text, for scripts, quick links, AI commands and focus time |
| CMD-134 | P1 | Back to the start of the palette at once or some seconds after it closed |
| CMD-135 | P1 | Recent files on the empty page, off at first |
| CMD-136 | P1 | An app's own keys hide it when it is in front (companion) |
| CMD-137 | P1 | Short names of several words |
| CMD-138 | P1 | Held keys shown while recording a shortcut, saved after 1.5 seconds |
| CMD-139 | P1 | Temperature unit, and the user's own currency for "20 usd" |
| CMD-140 | P2 | An icon in the panel, only where the desktop has a place for it |
| CMD-141 | P2 | Proxy: the system's, none, or an HTTP or SOCKS5 address without a login |
| CMD-142 | P1 | Guests, place and notes in New event, after semicolons |
| CMD-143 | P2 | Card: what is left today |
| CMD-144 | P2 | Card: the note changed last |
| CMD-145 | P1 | `daylayer run <id> name=value`, checked against what the command asks for |
| CMD-146 | P2 | One sign, ✦, for Ctrl+Alt+Shift+Super and Hyper |
| CMD-147 | P1 | Compact and inline scripts, the latter with a refresh time |
| CMD-148 | P2 | Themes: a gradient for the palette |
| CMD-150 | P2 | Three to six pictures in a row on pages with pictures; Ctrl and + or - |
| CMD-151 | P1 | Actions under an action in Ctrl+K: Open with, moving a window, setting a shortcut |
| CMD-152 | P2 | One line of My year as a picture |
| CMD-153 | P2 | Theme gallery: ready themes with a preview, used with one press, no download |
| CMD-155 | P2 | Icons of websites for quick links and bookmarks, off at first ([ADR 0032](../adr/0032-fetching-from-websites.md)) |
| CMD-156 | P2 | Title and picture of a link's page, off at first (ADR 0032) |
| CMD-157 | P1 | Offline translation with Argos Translate, if installed; never falls back to a website |
| CMD-158 | P2 | Translation while typing: by itself offline, with its own switch for MyMemory |
| CMD-180 | P1 | Link to a browser extension of Daylayer's ([ADR 0035](../adr/0035-browser-extension.md)): native messaging through `daylayer browser-host`, for Chrome, Chromium, Edge, Brave, Vivaldi and Firefox; off at first |
| CMD-181 | P1 | Open tabs of all connected browsers in the palette, without private windows: go to, copy the address, close |
| CMD-182 | P1 | New quick link filled in from the browser's tab (the rest of CMD-034) |
| CMD-183 | P1 | Websites that rest in focus time: a list, or all but the list |
| CMD-184 | P1 | A calm page in place of a resting website, which opens it for some minutes after a wait of ten seconds |
| CMD-185 | P1 | Settings page "Browser": connect and disconnect, steps to load the extension, what each part may see |
| CMD-186 | P2 | Packages of the extension for Chromium browsers and Firefox (`scripts/package-browser-extension.mjs`); published nowhere |
| CMD-187 | P1 | An icon in the panel for single features, each with a small menu: clipboard, notes, monitor, calendar, screenshots, Customise, focus time, AI, widgets. The first four are on where the feature is on; each has a switch on its feature's page |
| CMD-188 | P1 | Alias and hotkey set in the palette's list of actions, under **Configure...** |
| CMD-189 | P1 | A card of two halves for an answer: what was asked and what comes out, for sums, money and translations |
| CMD-190 | P1 | A list at the right of the search that narrows a page (Ctrl+P), such as the types of files |
| CMD-191 | P1 | Signs at the start of the search ask one feature alone: `>`, `:`, `@`, `??`, `!`, `/`, `~/`, `?` |
| CMD-192 | P2 | Ready-made aliases, which give way to the user's own |
| CMD-193 | P2 | Emoji listed for ":" and two letters in the text of a snippet and in the AI chat |
| CMD-194 | P1 | Translator as a feature of its own: stacked window with Ctrl+S, Ctrl+P, Ctrl+K, primary action, commands made and removed in Settings |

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

## Calendar and cards

- **Reading:** `app/launcher/calendar.cpp` asks `org.gnome.evolution.dataserver.Sources5` for the calendars the user shows in GNOME and `Calendar8` for their events, from 31 days back to 60 days ahead. It reads when the palette opens (at most once a minute), and every five minutes while reminders are on. With the feature off it reads nothing and forgets what it had. Events stay in memory.
- **Writing:** only **New event** writes, and only after the palette's own confirmation. Nothing else is changed or deleted.
- **Calls:** `core::meetingLinkIn` accepts `https` links of known services only. A link opens after a key press or a click, never by itself.
- **Limits:** an occurrence that was moved out of the 60 days still shows at its old time. Accepting and declining invitations, joining automatically and a menu bar agenda are not built.
- **Cards** (`app/launcher/widgets.cpp`, `app/qml/palette/WidgetRow.qml`): each belongs to a feature and is left out while that is off. They update when the palette opens and every ten seconds while it is open. The row is off at first: most of its cards belong to features that are off at first too, and it takes the height of two results.

## Network use

The weather card is the one exception to the rule below: once the user turns it on and names a place, it asks open-meteo.com when the palette opens, at most every half hour.

The palette goes online only after the user chooses a row that says so: currency rates (ecb.europa.eu), crypto prices (api.coinbase.com, no account), weather (open-meteo.com), a word's meaning (dictionaryapi.dev), a translation (MyMemory, api.mymemory.translated.net, no key; the text goes there). Pinned calculator answers are saved in `daylayer.conf`; the rest of the calculator history stays in memory. Asking Claude sends the question, or the selected text, to Anthropic through the user's own `claude` program, started without tools. Web searches hand an address to the browser. To search with "the browser's own" engine, Daylayer reads that setting from a Chromium browser's profile; it reads nothing else there, and only when a search is started, unless Bookmarks or Browser history is on. Browser history (CMD-119) reads a copy of the browsers' files in `/run/user/<id>`, which goes at once, with the `sqlite3` program; the pages stay in memory until the palette opens again.

Limits: an app or browser that Daylayer starts itself (a browser other than the default, or "Open with...") may show "is ready" instead of coming to the front, because GNOME gives it no activation token. Selected text is read when the page opens, if the desktop offers it.

## Acceptance tests

Open launcher with supported shortcut or desktop entry; search app and tool; execute in keyboard-only flow; show a meaningful empty state; malformed expression cannot execute code; no blocking index scan; unsupported global shortcut has setup guide.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
