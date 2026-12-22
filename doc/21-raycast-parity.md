# Raycast parity

What Raycast does, compared with Daylayer, feature by feature (researched 2026-12-22 from the Raycast manual at manual.raycast.com and 13 Raycast videos; the videos' findings are in [22-raycast-videos.md](22-raycast-videos.md)). The maintainer decided on 2026-12-22 to close these gaps: the palette and settings first, then the missing core features, then AI that works without a subscription.

Status: HAVE (built), PARTIAL, PLANNED (has an ID), MISSING, N/A (needs Raycast's cloud or account, or the OS does not allow it). A missing item gets a feature ID in its module doc when it is built. HAVE means built, not tested by hand.

## Raycast manual vs Daylayer: non-AI gaps

Compared on 2026-12-22. Raycast side: the Basics, Core Features and Power Features sections of `raycast-manual-full.md` (lines 1 to 5323). AI, iOS, Account/Teams/Enterprise and Raycast Agents are left out.

Daylayer side: docs and code in the repository (paths below are relative to it). **HAVE** means the Daylayer docs say it is built. Almost nothing in Daylayer is hand-tested yet (see `doc/09-progress.md`), so HAVE does not mean it was checked on a real desktop.

Status key: HAVE, PARTIAL (exists, parts missing), PLANNED (has a Daylayer ID, not built), MISSING (in no Daylayer doc), N/A (macOS or Windows only, or needs a Raycast account or cloud).

### 1. Quickstart and onboarding

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Getting-started guide | Quickstart page and video: search, action panel, quicklink, hotkey, store, essentials | HAVE | `site/get-started/first-steps.md`, welcome tour `app/qml/settings/WelcomeTour.qml`, Guide page `GuidePage.qml`, "What can I type?" page |
| Tip to set a hotkey (Alt + first letter) | Suggests a simple hotkey scheme | PARTIAL | Palette tips at the foot (`Palette.qml` tips list) mention Ctrl+K for keys; no suggested scheme |
| "Try some everyday essentials" | Points to clipboard, calculator, emoji, snippets, windows | HAVE | Try it buttons that type an example into the palette (`SettingsBackend::tryInPalette`), first-steps page |
| Ask the manual from AI (`@manual`) | Manual as an AI source | N/A | AI, other agent's scope |

### 2. Search bar and root search (UI/UX)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Single search bar, focused on open | Type at once | HAVE | `app/qml/palette/Palette.qml`; focus after hotkey measured in `doc/09-progress.md` |
| Contextual placeholder text | Placeholder says what can be searched here | HAVE | `paletteModel.placeholder`, e.g. "Search apps, files and commands, or type a calculation" |
| Compact mode | Only the search bar until you type; collapses on focus loss | HAVE | General, Compact palette; rendered offscreen, not tested by hand |
| Favourites shown as icons in compact mode | Option | MISSING | Needs compact mode |
| Launch apps with fuzzy match | `slk` finds Slack | HAVE | CMD-001, CMD-020, `site/palette/basics.md` ("vsc" finds VS Code) |
| URL detection | Typed URL surfaces open-in-browser; infers https | HAVE | CMD-019; "That is not a web address." handling in launcher |
| Files in root search | Files inline with apps and commands | HAVE | `site/palette/basics.md`; can be turned off in Files settings |
| Shift+Tab to parent folder while browsing | Go up a directory | PARTIAL | Path browsing with `~/` and `/` exists (`site/palette/files.md`); no Shift+Tab-to-parent key documented (Backspace edits the path) |
| Recent files in empty root view | Empty search shows recent files | PARTIAL | "Recent" section holds recent commands; recent files are a separate "Recent files" page |
| Command arguments inline (up to 3 fields, Left/Right between them, text/password/dropdown) | Fields beside the search text | PARTIAL | Scripts take up to 3 arguments, asked one after another in the search field; password and dropdown asked as plain text (`site/build/script-reference.md`) |
| Alias + space focuses first argument | Fast argument entry | PARTIAL | Quick links with blanks take words after the name (`ghr qt qtbase`); not a general rule for all commands |
| Search contacts / create contact | Apple Contacts | N/A | macOS only. Linux equivalent (Evolution Data Server address book) MISSING; `doc/18-launcher-research.md` calls it a community extension idea |
| Ranking: exact alias > alias prefix > fuzzy title > subtitle/keywords > frecency | Defined order | HAVE | `doc/modules/cmd.md` ("prioritize exact/alias matches and recency"), `core/palette/fuzzy.cpp`, `PaletteStore::useScore` |
| Per-query learning ("cal" learns Calendar vs Calculator) | Frecency per query | PARTIAL | Frecency is per command, not per query; the store keeps no queries on purpose (`core/palette/palette_store.h`) |
| Reset ranking | Clear learned frecency for one command | HAVE | Action "Forget that I used it" (`app/launcher/launcher.cpp`) |
| Root search sensitivity Low/Medium/High | Fuzzy strictness setting | MISSING | No setting in `GeneralPage.qml` |
| Calendar events at top of empty root | Today's next event | PLANNED | CMD-029; iCal parser only (`core/calendar/ical.cpp`) |
| System settings panes as results | Each pane a result | HAVE | CMD-014, "pages of the system settings" in `site/palette/basics.md` |
| Raycast settings as results | Search reaches Raycast preferences | PARTIAL | "Daylayer settings" command and feature pages exist; individual settings are not palette results |
| Colour preview in root search | Hex/rgb/hsl/oklch preview, copy as format | PARTIAL | `#356ac3` gives codes (hex, RGB, HSL in `core/answers/answers.cpp`); no oklch/lab/hwb input or output |
| Favourites section on top | Pinned items on empty search | HAVE | CMD-009, Ctrl+F |
| Reorder favourites (move up/down) | Cmd+Shift+Up/Down | MISSING | Only add/remove favourite |
| Alias badge next to command | Tag shown in list | HAVE | Alias chip in the row delegate (`Palette.qml`) |
| Hotkey shown on selected command | Keys shown in list | MISSING | Not in the row delegate |
| Pop to root after N seconds | Immediately .. 180 s | PARTIAL | "Clear the search when the palette opens" on/off only |
| Show on screen with mouse / active window / primary | Multi-monitor choice | N/A | GNOME Wayland does not let a client choose its position (`doc/09-progress.md`, window placement); with the companion it might, not researched |
| Search history with Up arrow | Cycles through past searches | PARTIAL | Up on an empty field brings back the last query only (`Palette.qml` `lastQuery`) |
| Reset search history setting | Clear stored searches | N/A | Daylayer stores no search history beyond the last query |
| Fallback commands (configurable, reorder, add/remove from action panel) | Shown when nothing matches | PARTIAL | "Search the web" and site search show as fallbacks; the list is fixed, not user-configurable |
| Disable command (hide from root) | Per command | PARTIAL | Whole extensions turn on/off (ADR 0012, `HomePage.qml`); no per-command hide |
| Copy deeplink | URL to run a command | HAVE | "Copy as a command" gives `daylayer run <id>` (`site/build/command-line.md`) |
| Toast / HUD after an action | Short confirmation | HAVE | `statusText` in the palette foot ("Copied", "Saved...") |
| Results grid views (emoji, screenshots) | Grid layout | HAVE | Palette `GridView` for grid pages; picker window grid for emoji |

### 3. Action panel (UI/UX)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Open with Cmd/Ctrl+K | Lists all actions | HAVE | `PaletteActions.qml`; Tab also opens it |
| Enter runs primary action | First action | HAVE | `root.run(0)` |
| Ctrl+Enter secondary action | Second action | HAVE | `root.run(1)` |
| Alt+Enter / Ctrl+Shift+Enter tertiary action | Third action | MISSING | |
| Primary action shown on top, sections below (Favorites, Configure, Deeplink, Manage) | Grouped sections | PARTIAL | Main two actions, a line, then the rest; no named sections |
| Search for actions (type to filter) | Fuzzy filter inside panel | HAVE | `PaletteActions.qml`; tested offscreen |
| Keys shown on the right of each action | Shortcut caps | HAVE | Key caps in `PaletteActions.qml` |
| Sub-menus and inline views (e.g. hotkey recorder inside panel) | Nested menus | PARTIAL | Actions open palette pages ("Set a keyboard shortcut..." shows "Press the keys, then Enter"); no sub-menu inside the panel |
| Configure Command (set hotkey, set alias, delete them, open settings) | Ctrl+Shift+, | PARTIAL | Set/change alias and shortcut in the panel; "Open the command's settings page" not offered; no Ctrl+Shift+, key |
| Configure extension from panel | Opens extension settings | MISSING | Feature pages exist in Settings but no panel action leads there |
| Destructive actions in red | Warns visually | MISSING | Confirmation exists for system commands ("ask first"); no red style found |
| Actions by item type (apps, files, events) | Tailored lists | HAVE | Apps and files action tables in `site/palette/basics.md`, `site/palette/files.md`; events PLANNED (CMD-029) |
| Share... action | System share sheet | N/A | No share portal on GNOME; closest is copy file / open with |

### 4. Command aliases and hotkeys (UI/UX)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Alias for any command, app, script, quicklink | Short keyword | HAVE | CMD-022, AUT-014, `site/get-started/shortcuts.md` |
| Alias strict prefix match | Exact and prefix rank first | HAVE | cmd.md ranking; alias matching is not described in detail, not verified in code |
| Multi-word aliases, lowercase, shown with ␣ | Format rules | MISSING | No documented format rules |
| Global hotkey for any command | Works outside Raycast | HAVE | INP-005, ADR 0014; portal or companion |
| Set hotkey from action panel | Inline recorder | HAVE | "Set a keyboard shortcut..." |
| Recorder shows keys as caps live | Styled keys | PARTIAL | `KeyField.qml` shows the combination text; palette shows it in the search field |
| Auto-save countdown (~1.5 s) | Saves without Enter | MISSING | Enter needed |
| Conflict warning naming the other command, with Overwrite | Red + owner name | PARTIAL | Keys taken by GNOME or other apps shown red (companion); between Daylayer commands the last one silently wins (`site/get-started/shortcuts.md`) |
| "Already used by launcher hotkey" error | Can't overwrite | PARTIAL | Same red box only when the companion reports it |
| Clear hotkey (x button / Backspace) | Remove | HAVE | Backspace for none (`ShortcutCard.qml`) |
| Multi-modifier-only hotkeys (Ctrl+Shift) | No regular key | MISSING | GNOME accelerators need a key; would need research |
| Double-tap modifier hotkeys | Cmd Cmd | N/A | Needs reading raw key events; AGENTS.md rule 2 forbids keyboard hooks; GNOME offers no such accelerator. Closest: normal combination |
| Single-tap modifier / left vs right modifier | Right Cmd alone | N/A | Same reason |
| Single key (fn, Win, F13-F18) | No modifiers | PARTIAL | GNOME can bind a lone F13-F24 or Super through the companion's `grab_accelerator`; not documented or tested |
| Physical key vs key equivalent for layouts | Per-key choice | MISSING | Not documented |
| Shortcuts page: full list, search | All commands inline | HAVE | `ShortcutsPage.qml` with search, short name and keys columns |
| Shortcuts page filters by category / "Hotkey set" / "Alias set" / enabled | Filters | MISSING | Search only |
| Suggested hotkeys from usage (Add, Add all, Dismiss) | One-click suggestions | MISSING | Usage counts exist in `PaletteStore`, could feed it |
| App hotkey action: toggle visibility vs always show | Hide app if in front | MISSING | Hotkey only launches |

### 5. Keyboard shortcut table (UI/UX)

| Shortcut | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Open launcher hotkey | Cmd/Alt+Space | HAVE | Ctrl+Alt+Space |
| Esc: back, then close | Pops view, closes at root | HAVE | `handleKey` Escape |
| Esc clears search text first | Then closes | HAVE | `Palette.qml` handleKey; tested offscreen |
| Esc behaviour setting (back vs close and pop to root) | Setting | MISSING | |
| Backspace on empty search goes back | Pop view | HAVE | `Qt.Key_Backspace` pops page |
| Cmd+Esc pop to root | Jump to root | HAVE | Ctrl+Esc; not tested |
| Ctrl+W close window | Close | MISSING | |
| Ctrl+, open Settings | From the launcher | MISSING | No `Key_Comma` handler |
| Ctrl+Shift+/ open user guide | Opens manual | MISSING | "What can I type?" command exists, no key |
| Up/Down, Enter | List movement | HAVE | |
| Ctrl+Up/Down jump between sections | Section jump | HAVE | `PaletteModel::sectionStart`; keys tested offscreen |
| Alt+Up/Down page jump | Page through results | PARTIAL | PageUp/PageDown do it |
| Page navigation keys setting (brackets vs arrows) | Setting | MISSING | |
| Ctrl+N / Ctrl+P (Emacs) | On by default | HAVE | `handleControlKey` |
| Ctrl+B / Ctrl+F left/right (Emacs) | Grid movement | MISSING | Ctrl+F is favourite in Daylayer |
| Vim bindings Ctrl+J/K/H/L | Optional | MISSING | Ctrl+K is the action panel |
| Ctrl+F favourite | Add to favourites | HAVE | |
| Ctrl+Shift+D disable command | Hide | MISSING | No per-command disable |
| Common item keys: Ctrl+O open, Ctrl+Shift+O reveal, Ctrl+Alt+O open with, Ctrl+Y preview, Ctrl+E edit, Ctrl+I info, Ctrl+D duplicate, Ctrl+. pin, Ctrl+X delete, Ctrl+Shift+X delete all | Shared keys | PARTIAL | Ctrl+Space preview; in the picker Ctrl+P pin, Ctrl+E rename, Delete remove, Ctrl+K actions; the rest are actions without keys |
| Ctrl+C copy / Ctrl+Shift+C copy secondary | Copy keys | PARTIAL | Ctrl+C copies in full preview only |
| Form keys: Ctrl+Enter submit, Tab/Shift+Tab fields | Forms | N/A | Daylayer has no palette forms; it asks one value at a time |
| Alt+1..9 run row by number | Not in Raycast | HAVE (extra) | `Palette.qml` Alt+digit |
| Report bug / request feature keys | Extension feedback | MISSING | |

### 6. Import and export

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Export everything to one file | `.rayconfig`, 11 categories | MISSING | Data lives in `~/.config/daylayer/daylayer.conf` and the palette store JSON; no export command. Module specs only say "Export user data in documented formats" |
| Encrypted export with passphrase | 8+ chars | MISSING | |
| Export / import snippets as JSON | Separate commands | HAVE (CLP-026) | "Export snippets" writes Raycast's format to Downloads (file 0600); "Import snippets" reads it |
| Export / import quick links as JSON | Separate commands | HAVE (CMD-032) | Raycast's format; `app/launcher/snippets.cpp` |
| Import shortcuts/aliases | Part of the bundle | PLANNED | INP-017 shortcut import/export |
| Scheduled exports, keep last N, skip on battery | Pro | MISSING | |
| Selective import with category checklist | Pick categories | MISSING | |
| Duplicate handling on import | Skip same link/keyword | PARTIAL | Snippets and quick links: a taken name is skipped and counted (`PaletteStore::importSnippets`) |
| Automatic weekly backups and restore | Safety net | MISSING | |
| Import snippets from Espanso, TextExpander, aText, Alfred | Other tools | PARTIAL (CLP-053) | Espanso match files (plain matches; vars and forms left out) and Alfred's snippet JSON files (unzip the `.alfredsnippets` archive first). No TextExpander or aText |
| Migrate from v1 | Raycast-only | N/A | |

### 7. Settings window (UI/UX)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Sidebar with General, Launcher, Shortcuts, Keyboard, Advanced, About, then each extension | Layout | HAVE | Home, General, Shortcuts, Guide, then one page per feature (`SettingsWindow.qml`, `FeaturePage.qml`) |
| Search settings (Ctrl+F) | Find any setting | HAVE | "Search settings" field in `SettingsWindow.qml`; Ctrl+F key not verified |
| Open at login | Toggle | HAVE | "Run at login" |
| Show in menu bar / tray | Toggle | MISSING | No tray icon; `doc/04-platform-feasibility.md` says GNOME may lack a tray host |
| Launcher hotkey field | Change main key | HAVE | Activation shortcut card, or GNOME Settings without the companion |
| Follow system appearance / light / dark | Theme | HAVE | Theme System/Light/Dark, six accents |
| Interface size (Default, Large, Larger) | Scale everything | MISSING | Follows OS scale only |
| Window mode compact/expanded | Setting | MISSING | |
| Region: location, temperature unit, currency for the calculator | Setting | MISSING | Weather asks for a city; currency is per query |
| Customize search sources (files, contacts) | Toggles | PARTIAL | Files toggle in Files settings, bookmarks in Web settings |
| Escape key closes other windows | Setting | MISSING | |
| Auto-switch input source on open | For non-Latin layouts | MISSING | Would need IBus/GNOME input source switching; not researched |
| Favicon provider (or none) | Network choice | N/A | Daylayer fetches no favicons, which fits rule 5 |
| Proxy / extra certificate authority | Connection | MISSING | Few network calls; low priority |
| About: version, changelog, feedback | About tab | PARTIAL | Version and licence in General; no changelog or feedback link |
| Per-command enable toggle in extension pages | Hide commands | HAVE | `CommandTable.qml`, on each feature page and under Shortcuts; tested offscreen |
| Per-app alias, hotkey, disable in Applications settings | Inline per app | PARTIAL | Shortcuts page lists apps with alias and keys; no "disable app" |
| App search scopes (extra folders) | Add folders | MISSING | Desktop entries from standard XDG paths only |
| Warnings to restore ("ask before deleting") | Toggles | MISSING | |

### 8. New in v2 items not covered elsewhere

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Fresh design, compact mode | Liquid Glass redesign | PARTIAL | UX revamp (2026-12-22): macOS-like settings, tokens, soft edge on the palette; no compact mode |
| Files and settings in root search | No separate command | HAVE / PARTIAL | Files yes; settings entries no |
| App symlinks in root search | Symlinked apps | N/A | Desktop entries on Linux |
| Sort a folder by date modified / created / name | Dropdown while browsing | MISSING | |
| Auto-excluded build/cache folders with a restore list | Self-learning exclusions | PARTIAL | Built-in exclusion list, user extra list (`app/launcher/file_index.cpp`); no "excluded automatically" list with restore |

### 9. Snippets

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Create snippet (name, text) | Form | HAVE | "New snippet" asks name then text (`app/launcher/launcher_pages.cpp`) |
| Multi-line snippet editor | Text area | PARTIAL | Still the one-line field; "Use the copied text" takes copied text of any length (CLP-052). A real form is to come |
| Keyword separate from name | Trigger keyword | HAVE (CLP-049) | Typing the keyword in the picker lists it first; it does not expand in other apps |
| Keyword auto-expansion in any app | Type keyword, replaced | PLANNED | CLP-032 (P2), INP-021. Not possible without reading keys; an IBus/GNOME input-method engine could do it within ADR 0015's approach, not researched |
| Expansion mode (immediately / after delimiter keep / discard), expand within words | Settings | PLANNED | Depends on CLP-032 |
| Disabled apps for expansion, injection delay, response time, completion sound | Settings | PLANNED | Depends on CLP-032 |
| Search snippets by name or content | List | HAVE | Snippets tab in the picker (`app/picker.cpp findSnippets`) |
| Paste into the active app | Primary action | HAVE | Typed through the companion input method (ADR 0015), else copied |
| Primary action setting (paste vs copy) | Setting | MISSING | Automatic: types if possible |
| Copy to clipboard action | Secondary | HAVE (CLP-052) | Ctrl+Enter in the picker |
| Edit, duplicate snippet | Actions | HAVE (CLP-052) | Buttons on the picker's card; editing asks each field in the palette |
| Pin snippets | Top of list | HAVE (CLP-050) | Star or Ctrl+P in the picker |
| Tags and tag filter | Organize | HAVE (CLP-051) | Type `#tag` in the picker |
| Save clipboard entry as snippet | From history | HAVE | CLP-038 in the clipboard picker (Ctrl+K), and "Save as a snippet" on the text page |
| Snippet length limit 65K | Limit | N/A | No documented limit |
| Delete confirmation | Setting | HAVE (CLP-052) | Always asks: press the bin twice. No setting |
| Ctrl+1..8 quick insert | Keys | HAVE (CLP-052) | In the picker's Snippets tab |
| Library of ready snippets (ray.so/snippets) | Ideas | MISSING | |
| Shared team snippets | Teams | N/A | Needs accounts |

### 10. Quicklinks

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Create quicklink: URL, file, folder, deeplink | Form | HAVE | CMD-018, "New quick link" (`site/palette/basics.md`) |
| `{argument}` with names, up to 3 | Search URLs | HAVE | `{query}` and named blanks (`core/palette/quick_link.h`), last blank takes the rest |
| Argument default values and options lists | `default=`, `options=` | PARTIAL (CMD-030) | `default=` works; `options=` works in snippets, where a typed start picks the option, not as a list to choose from in quick links |
| Custom icon / favicon | Auto favicon | MISSING | Generic icon; favicon fetching would be a network call |
| Open With a chosen app | Per link | HAVE (CMD-033) | "Open it with an app..." on a link, from the apps for its scheme |
| Tags and tag filter | Organize | HAVE (CMD-031) | Asked when a link is made or edited; `#tag` on the Quick links page |
| Pin quicklinks | Top of Search Quicklinks | PARTIAL | Favourites work on any palette item |
| Search Quicklinks command | List | HAVE | "Quick links" page |
| Edit, duplicate, copy name/link | Actions | HAVE (CMD-031) | Ctrl+K on a link |
| Hide in root search | Per link | HAVE (CMD-031) | "Leave out of the search"; the Quick links page still lists it |
| Add from library (hundreds) | Ready-made | HAVE | 95 sites with `!` and own sites (`site/palette/web.md`) |
| Autofill from browser tab or clipboard | On create | PARTIAL (CMD-034) | A copied address is offered; reading the browser's tab needs a browser extension |
| Pass selected text as argument when run by hotkey | Setting | HAVE (CMD-034) | Always, no setting: a link with blanks opened from its row or shortcut takes the selected text, else the copied text |
| Prefer existing browser tab | Focus open tab | N/A | Needs browser automation; macOS-only in Raycast |
| Show link previews | Preview pane | MISSING | |
| Import/export JSON | Commands | HAVE (CMD-032) | |
| Shared quicklinks | Teams | N/A | |

### 11. Clipboard history

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| History of text, images | Kinds | HAVE | CLP-002, CLP-003 in part; needs the companion for all copies |
| Files kind | Copied files | HAVE | CLP-003: `text/uri-list` of local files, shown with paths, copied back as files; Files filter |
| Links, emails, colours as kinds | Detected kinds | PARTIAL | All, Text, Links, Pictures, Colours filters; no Emails |
| Filter by type (Ctrl+P) | Dropdown | HAVE | Segmented filter in the picker; Ctrl+P is pin in Daylayer |
| Search entries | Text search | HAVE | CLP-005 |
| Enter pastes into active app | Paste | HAVE | Types text through the input method with the companion; pictures copied |
| Primary action setting (paste vs copy) | Setting | HAVE | CLP-035; Ctrl+Enter does the other |
| Keep every original format, "Paste as..." rich/plain/HTML/RTF | Formats | MISSING | Stores plain text and PNG only |
| Paste as plain text / prefer plain text | Strip formatting | HAVE (by design) | Only plain text is stored, so pastes are plain |
| Group multiple files/items copied at once | One entry | MISSING | |
| Rename entry | Ctrl+E | HAVE | CLP-036 |
| Edit content before paste | Action | HAVE | CLP-037, Ctrl+K, Edit, then paste |
| Pin entry | Ctrl+. | HAVE | CLP-004, Ctrl+P |
| Delete entry | Ctrl+X | HAVE | Delete key |
| Delete entries from last 5/15/30 min, 1/24 h | Bulk by time | HAVE | CLP-039: last 5 min, 1 h, 24 h, with a second Enter |
| Delete all | Ctrl+Shift+X | HAVE | "Clear all, but the pinned clips" |
| Pause history | | HAVE | Pause until pressed again or Daylayer ends |
| Keep history for 1 day .. unlimited | Retention | HAVE | CLP-014: clips kept and days kept, 0 = no age limit |
| Persist across restarts | Implicit | HAVE | "Keep it after a restart", off at first, 0700/0600 files |
| Encrypted on disk | Encrypted DB | MISSING | Gap noted in `doc/18-launcher-research.md` |
| Copy text from image (OCR) | On-device | PLANNED | AI-001, CAP-020 |
| Text recognition of copied images for search | Fast/Accurate | PLANNED | AI-001 to AI-005 |
| Copy text from QR code in an image | Decode | PLANNED | CLP-023 (encode built, decode planned) |
| Save entry as snippet | Action | HAVE | CLP-038 in the picker, and the text page |
| Disabled applications (don't record) | Per app | HAVE | CLP-027: list of app names or ids; needs the companion; password-manager copies left out (CLP-015) |
| Source app per entry | Shown | HAVE | CLP-041, CLP-042; needs the companion (new extension after a logout) |
| Update history after action (move to top) | Setting | MISSING | |
| Show link previews / favicons | Setting | N/A | Would be a network call per link; fits rule 5 only as opt-in |
| Paste sequentially, reset sequence, newline option | Paste older items one by one | PARTIAL | CLP-040: from the chosen clip to the newest, one per Ctrl+Alt+V, Enter; picking another clip resets it; no newline option |
| Share... action | Share sheet | N/A | No share portal on GNOME |
| Universal Clipboard | Apple devices | N/A | macOS only; KDE Connect / GSConnect is the Linux equivalent |
| Multi-select and concatenate | Not in Raycast | PLANNED | CLP-017 |
| Clipboard history hotkey | Own hotkey | HAVE | Ctrl+Alt+V, own picker window at the text cursor |
| `{clipboard offset=N}` placeholder | Older entries | MISSING | See placeholders |

### 12. Notes

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Floating notes window toggled by hotkey | One window | PLANNED | NOT-001, NOT-014; today `note` appends a line to `Daylayer notes.md` |
| Create note / create daily note | Commands | PARTIAL | `note an idea` adds a line; no separate notes, no daily note |
| Search notes by title and content | Command | PLANNED | NOT-012 |
| Markdown shortcuts, `/` menu, format bar, Ctrl+B etc. | Editing | PLANNED | NOT-009, NOT-019 |
| Headings, code block, quote, lists, task lists, strikethrough, links | Formats | PLANNED | NOT-010, NOT-019 |
| Toggle task with Ctrl+Enter | Checklists | PLANNED | NOT-010 |
| Inline emoji with `:` in notes | Picker | MISSING | |
| Images in notes (add, paste, drag) | Up to 20 MiB | PLANNED | NOT-018 screenshot attachments |
| Reorder list items by drag / keys | List editing | MISSING | |
| Many notes as a stack, browse, back/forward Ctrl+[ ] | Navigation | PLANNED | NOT-004 tabs is close |
| Pin notes, Ctrl+0..9 to open pinned | Pinning | PLANNED | NOT-011 |
| Delete with Recently Deleted and restore | Trash | PARTIAL | NOT-031 revision history PLANNED; no recently deleted |
| Zoom content | Ctrl +/- | MISSING | |
| Copy / export as Markdown or HTML | Export | PLANNED | NOT-023 |
| Escape key loses focus setting | Setting | MISSING | |
| Cloud sync of notes | Pro | PLANNED (own way) | NOT-041 optional user-controlled backup/sync |

### 13. Focus

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Start focus session with goal and duration | Form | PARTIAL | "Focus time" 25/50/90 min or any length up to 24 h, notifications off (SYS-016, SYS-036); no goal, no open-ended duration |
| Block apps | Quit blocked apps | HAVE (SYS-036) | Apps listed in Focus settings are quit when focus starts and whenever they start (companion), and the palette does not start them |
| Block websites | Block page | MISSING | Needs a browser extension (same doc) |
| Allow mode (block everything except) | Mode | MISSING | |
| Focus categories (built-in, custom) | Reusable groups | MISSING | |
| Floating focus bar / move to menu bar | Countdown | MISSING | |
| Pause, resume, edit, complete, toggle commands | Control | MISSING | |
| Snooze a blocked app, snooze duration setting | Escape hatch | MISSING | |
| Sleep-aware sessions, 24 h max | Behaviour | MISSING | |
| Deeplinks `focus/start?...` | Automation | PARTIAL | `daylayer run <id>` runs commands but takes no parameters |
| Natural-language duration ("until 4:30pm") | Duration | PARTIAL | Timers parse `remind me at 17:30`; focus does not |
| Restore apps quit by focus | Setting | MISSING | |
| Pomodoro rounds and breaks | Not in Raycast core | PLANNED | NOT-030 |

### 14. File search

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Search by file name from root search | Inline | HAVE | CMD-002, `app/launcher/file_index.cpp` |
| Search Files command with details panel (metadata) | Wider view | HAVE (FIL-066, FIL-067) | "Search files" page with a type filter (Ctrl+P); the Ctrl+Space preview lists name, where, kind, size, dimensions, created, modified |
| Empty Search Files shows recent files | Recent list | HAVE | "Recent files" page |
| Type a path to open it | Path command | HAVE | `~/` and `/` browsing |
| Tab into a folder, Shift+Tab up | Path browsing | HAVE (FIL-074) | `PaletteModel::pathStep`; needs the palette window to call it on Tab |
| Re-index now | Command | HAVE (FIL-072) | "Read the file names again" |
| Sort a folder by date modified / created / name | Dropdown | PARTIAL (FIL-073) | Name or date changed, in Settings; not by date created |
| Index home by default, hidden excluded | Defaults | HAVE | Hidden files included but ranked after others |
| Respect `.gitignore`, `.ignore`, own ignore file | Ignore files | HAVE (FIL-068) | `.ignore`, `.daylayerignore` and `~/.config/daylayer/ignore`; `.gitignore` is not read, so files of Git projects stay findable |
| Exclude from index action (writes ignore file) | One action | HAVE (FIL-069) | "Leave out of the search" |
| Search scopes (add folders, drives) | Setting | HAVE (FIL-070) | Home plus mounted drives and "Also search" folders, or the whole computer |
| Ignore patterns | Globs | HAVE | "Also leave out" (name, path, `*.log`) |
| Include hidden files toggle | Setting | HAVE (FIL-071) | "Hidden files" in Settings, on at first |
| Index network and removable drives | Toggle | PARTIAL | `/media`, `/mnt`, `/run/media` included; no toggle, network shares not mentioned |
| Keep files from removed volumes | Toggle | MISSING | |
| Content search via OS index | Spotlight / Windows Search | HAVE | "Search inside files" through GNOME's index (Tracker/LocalSearch) |
| Reset file search settings | Reset | MISSING | |
| Low disk space block | Safety | N/A | Daylayer reads names on demand, no large index stated |
| Actions: open, open with, reveal, copy path, trash | Basics | HAVE | `site/palette/files.md` |
| Open in terminal (folders) | Action | HAVE | "Open a terminal here" |
| Save file as quicklink | Action | HAVE (FIL-075) | "Save as a quick link" on any file or folder |
| Duplicate file | Action | HAVE | "duplicate" in files actions |
| Toggle hidden files action | Action | MISSING | |
| Force re-index action | Action | MISSING | Index read on demand; first search 1.5 s |
| File actions beyond Raycast (rename, convert, zip, checksum, collection) | Not in Raycast | HAVE (extra) | `site/palette/files.md` |

### 15. Applications

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Open app or bring it to front | Primary action | HAVE | CMD-001; front-raising limited by activation tokens (cmd.md limits) |
| New app window | Windows-only in Raycast | HAVE | Desktop entry actions such as "New private window" |
| Show app on disk | Reveal | HAVE | "Show the app's file" |
| Copy path, copy name | Actions | HAVE (CMD-048) | Path of the `.desktop` file |
| Hide application | Action | HAVE (CMD-046) | Minimises its windows (companion) |
| Quit / force quit application | Actions | HAVE (CMD-046) | From the app's row (companion); also the "Running programs" list (SYS-008) |
| Restart application | Action | HAVE (CMD-047) | Companion |
| Uninstall application | Action | HAVE | "Uninstall..." (not tested); "Find leftover files..." lists its settings and cache folders to trash (CMD-049) |
| Open with arguments | Not core in Raycast | HAVE (extra) | CMD-023 |
| Run as administrator / different user | Windows | N/A | Linux equivalent would be pkexec; conflicts with "no silent privilege escalation" |
| Show info / package contents / bundle id | macOS | N/A | |
| App search scopes and deep search | Extra folders | MISSING | |
| Alternate app names / keywords | `iCal` finds Calendar | PARTIAL | Desktop entry `Keywords=` and `GenericName` probably used; not documented |

### 16. Extensions and store

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Built-in extensions turned on/off | Store and settings | HAVE | ADR 0012; 15 built-in features (`ExtensionCatalog.qml`, `HomePage.qml`) with search and On/Off filters |
| Store of community extensions | Install thousands | PLANNED | ADR 0010, CMD-026, AUT-018/019 |
| Store filters: installed, outdated, widgets, category | Navigation bar | PARTIAL | On/Off filters and two orders for built-ins only |
| Extension detail page (description, commands, screenshots) | Listing | HAVE | Feature pages with pictures, what to type, network use, settings (`FeaturePage.qml`) |
| Automatic updates, check for updates, version history | Background updates | PLANNED | AUT-023; ADR 0010 says updates on request, not in background |
| Create your own (SDK) | React/TS API | PLANNED | CMD-027, ADR 0005; scripts work today |
| Disable / uninstall extension from sidebar right-click | Actions | PARTIAL | Switch per feature; uninstall needs the store |
| Extension preferences (tokens, defaults) | Per extension | PARTIAL | Built-in feature settings only |

### 17. Translate

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Translate command with live source/target panes | Built-in, Pro | PARTIAL | Inline translation (CMD-044); "Translate it" opens Google Translate in the browser, or "Translate into English" through the AI (`text_page.cpp`, `launcher_tools.cpp`) |
| Detect language, word/char counts | In view | PARTIAL (CMD-044) | Counts under the translation; no detection, as MyMemory's documented API needs the source language |
| Language pickers, swap languages | Actions | PARTIAL (CMD-044) | Swap languages action; languages are named in the phrase, no picker |
| Inline translation `hello in german` | Root search | HAVE (CMD-044) | Asks MyMemory (mymemory.translated.net, free, no key) on Enter only |
| Copy / paste translation, copy source | Actions | PARTIAL (CMD-044) | Copy the translation, copy the original; no paste |
| Default source and target languages | Settings | HAVE (CMD-044) | Web settings, "Translate from" and "Translate into" |
| Use selected text as source on hotkey | Setting | PARTIAL | Selected text feeds Ctrl+T actions, including translate on the web |
| Custom translate commands with fixed pairs | Commands | MISSING | A quick link to a translate URL could stand in |
| Local/offline translation | Not in Raycast | MISSING | Would fit local-first (e.g. a local model), needs a dependency decision |

### 18. Emoji and symbols

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Search emoji and symbols by name | Grid | HAVE | CMD-012, picker window, Ctrl+Alt+E |
| Category filters | Navigation bar | HAVE | Emoji by Unicode group, symbols group |
| Paste into active app | Enter | HAVE | Input-method typing with the companion (ADR 0015), else copy |
| Copy to clipboard action | Ctrl+Enter | HAVE | Ctrl+Enter and Ctrl+K, Copy |
| Paste and keep window open | Action | MISSING | |
| Default skin tone | Setting | HAVE | Hand button, remembered |
| Per-emoji skin tone (paste/copy with tone...) | Submenu | HAVE | CLP-047, in Ctrl+K; the default tone stays |
| Copy Unicode code point | Action | HAVE | CLP-048, also the name |
| Pin emoji | Top of grid | HAVE | CLP-045, Ctrl+P, first in the clock group |
| Frecency ordering | Recent first | HAVE | CLP-044: clock group and search order |
| Custom keywords per emoji | Edit keywords | HAVE | CLP-046 |
| Column count / grid size | 6-10 columns, Ctrl +/- | MISSING | |
| AI results (meaning search) | AI | N/A | AI scope |
| `:` inline autocomplete in own text fields | Raycast UI only | MISSING | Possible inside Daylayer's own fields (notes, snippet editor) |
| `:` in any app | Not even Raycast does it | N/A | `doc/18-launcher-research.md`: not possible without reading keys |
| Replace system emoji picker (Super+.) | Hotkey | PARTIAL | Any key can be bound; GNOME's own Super+. belongs to IBus, not tested |

### 19. Calendar

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| My Schedule list (next meeting summary, days, weeks, months) | Command | PLANNED | CMD-029; parser in `core/calendar/ical.cpp`, not connected to Evolution Data Server |
| Next event at top of root search, Enter joins | Root search | PLANNED | CMD-029 |
| Join conference link (15 providers) | Detect links | PLANNED | Meeting links read by the parser (unit tested) |
| Create event | Form | MISSING | |
| Accept / decline, block time, email attendees, copy availability | Actions | MISSING | |
| Enabled calendars setting | Choose calendars | MISSING | |
| Auto-join meetings, camera preview, auto-transcribe | Automation | MISSING | |
| Menu bar agenda | Next event in menu bar | MISSING | No tray (see settings) |
| Default calendar app | Setting | MISSING | |

### 20. Calculator

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Inline math in root search | Always on | HAVE | CMD-004, `core/answers/calculator.cpp` |
| Percent of, percent change | `52% of 900` | HAVE | `12% of 80 + 10` |
| Unit conversion | `10ft in m` | HAVE | CMD-005 |
| Currency | `100 usd in gbp` | HAVE | ECB rates on request |
| Crypto | Bitcoin etc. | HAVE (CMD-045) | `1 btc in usd`; Coinbase's public rates, fetched only on Enter |
| Time zones `time in tokyo`, `5pm ldn in sf` | Zones | HAVE | `core/answers/dates.cpp` zoneAnswers |
| Time diff `diff Paris`, `time in 4 hours in SF` | Zones | HAVE (CMD-039) | `diff paris`, `time difference london tokyo`, `time in 4 hours in sf` |
| Dates `monday in 3 weeks`, `days until 31 Mar` | Dates | HAVE | `next friday`, `days until 25 dec` |
| `now`, `today`, `tomorrow` alone | Instant answer | HAVE (CMD-038) | `now` gives the time and ISO 8601 |
| Square root, powers, trig incl. hyperbolic/inverse | Math | HAVE (CMD-037) | `square root of`, `cot`, `sec`, `csc`, `sinh` and the rest; degrees with `deg` or `°` |
| Timespan `145 mins to timespan`, `90 seconds to mixed` | Durations | HAVE (CMD-040) | "2 h 25 min" |
| Work hours / workdays | `55h in workdays` | HAVE (CMD-040) | 8-hour workdays, 40-hour workweeks; `workdays until 31 dec`; `9:00 to 17:30` |
| CSS units with rem base setting | `2rem in px` | HAVE (CMD-041) | "Pixels to the rem" in `CalculatorSettings.qml` |
| Pixels at ppi | `2 inches in px at 72 ppi` | HAVE (CMD-041) | `2 in in px at 72 ppi` |
| Discounts, tip, VAT, split, compound interest | Money phrases | HAVE (CMD-036) | `15% tip on 80 split 2`, `20% off 80`, `120 incl 20% vat`, `1000 at 5% for 10 years` |
| Currency shorthand `USD1K`, `10K` | Shorthand | HAVE (CMD-045) | `usd1k in inr`, `10k usd in eur`; needs a currency |
| Number bases | `255 to base 7` | HAVE (CMD-037) | Bases 2 to 36 |
| Fractions `1.75 as fraction` | Fractions | HAVE (CMD-037) | 7/4 and 1 3/4 |
| Week number `week 44 2026` | Dates | HAVE (CMD-038) | Also `what week is it`, `week of 25 dec` |
| Unix time | Timestamps | HAVE | `unix 1700000000` |
| Functions round/min/max/sum/gcd | Functions | HAVE (CMD-037) | min, max, sum, avg, gcd, lcm |
| Transfer time `1 TB at 100 Mbps` | Data | HAVE (CMD-040) | |
| Weather in root search | Card | PARTIAL | `weather delhi` on request (open-meteo); no hourly card, no "here" |
| Flight tracker | Card | MISSING | Needs an online service; on request only if added |
| Travel time | macOS | N/A | macOS Maps only |
| Stock prices | Card | MISSING | `doc/09-progress.md`: "flights and stocks: no" |
| Colour conversion to oklch/lab/lch/hwb/cmyk/hsv | Formats | HAVE (CMD-035) | All nine formats, read and written; one row per format, Enter copies it |
| Colour ops: lighten, darken, mix, invert, complementary, opacity `at 50%` | Colour maths | HAVE (CMD-035) | Also saturate, desaturate, grey |
| Contrast check `contrast #fff on #000` | WCAG rating | HAVE (CMD-035) | Ratio and AA/AAA rating |
| Show history (3 months) | History | HAVE | "Calculator history", CMD-024; pins saved (CMD-043), the rest in memory until Daylayer ends |
| Put answer in search bar, swap units, refresh currencies | Actions | HAVE (CMD-042) | Ctrl+K on an answer |
| Copy unformatted answer, copy question and answer | Keys | HAVE (CMD-042) | Enter copies without grouping commas; "Copy as shown" and "Copy the question and answer" in Ctrl+K |
| Paste answer into active app (Ctrl+Enter) | Paste | MISSING | Typing through the input method is possible (ADR 0015), but the companion places the window at the text cursor first, which the palette does not want; needs palette work |
| Syntax highlighting of expressions | Colours | MISSING | Needs the palette search field (QML) |
| Decimal separator from locale | System | MISSING | The parser reads commas as thousands separators (`1,234`); a decimal comma needs a decision on how to read "1,5" |
| Dictionary `define` | Not in Raycast core | HAVE (extra) | dictionaryapi.dev on request |

### 21. Screenshots (Search Screenshots)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Search screenshots and recordings in a grid | Command | HAVE (CAP-052) | "Screenshots and recordings" grid, newest first, with thumbnails |
| OCR text search with `text:` | Filter | PLANNED | AI-005, CAP-020; needs an OCR library such as Tesseract (a new dependency) |
| `name:` and `date:` filters | Filters | HAVE (CAP-052) | `date:today`, `date:yesterday`, `date:week`, `date:month`, `name:` |
| Paste latest screenshot command | Command | PARTIAL (CAP-046) | "Copy the newest screenshot" copies; it does not paste, and has no global shortcut yet |
| Column count | 3-6 | MISSING | |
| Search scopes incl. other tools' folders | Folders | PLANNED | CAP-047 |
| Include all media | Toggle | MISSING | |
| Storage duration with pinned kept | Retention | PLANNED | FIL-065 old screenshots to Trash unless starred |
| Copy text from image | Action | PLANNED | CAP-020 |
| Capture tool itself | Not a Raycast core feature | HAVE (extra) | Daylayer's own capture, editor, scrolling capture |

### 22. Window management

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Halves, quarters, thirds, two thirds, centre | Commands | HAVE | WRK-007 with the companion (`site/palette/windows.md`) |
| Maximise, full screen, minimise | Commands | HAVE | |
| Restore previous size and position | Command | HAVE (WRK-043) | "Restore the size before tiling", in memory until Daylayer quits |
| Maximise height / width | Commands | HAVE (WRK-041) | |
| Move to screen edge (up/down/left/right) without resizing | Commands | HAVE (WRK-041) | Also centre without resizing |
| Fourths and sixths | Commands | HAVE (WRK-038) | |
| Reasonable size (60%) | Command | HAVE (WRK-041) | |
| Exact resize (W×H) and move to x,y | Commands | HAVE (WRK-040) | Typed in the palette; kept on the screen |
| Next/previous display | Commands | HAVE | "next screen", "previous screen" (WRK-045) |
| Next/previous workspace (move window) | Spaces / desktops | HAVE | WRK-010 |
| Switch to next/previous workspace | Commands | HAVE (WRK-009) | |
| Minimise all on this display | Command | HAVE (WRK-044) | Also "Hide all other windows" |
| Always on top, on all workspaces | Not core in Raycast | HAVE (extra) | WRK-011 |
| Grid overlay to pick a region | macOS | PLANNED | WRK-003/004 layout designer and zones are close |
| Window gaps, screen gaps | Settings | HAVE (WRK-042) | One gap for both |
| Left/Right half cycles sizes or moves between screens | Setting | HAVE (WRK-039) | Cycles 1/2, 2/3, 1/3; does not move to the next screen |
| Presets from other window managers | Setting | MISSING | |
| Custom commands (size, position, offsets) | Create Command | PLANNED | WRK-004 custom zones |
| Layouts: up to 8 apps per display with arguments | Create Layout | PLANNED | WRK-001, WRK-018, WRK-037 named sessions (ADR 0016) |
| Save current layout | Read windows on screen | PLANNED | WRK-028/037 |
| Other windows: minimise or close | Layout option | MISSING | |
| Duplicate built-in command as custom | Action | MISSING | |
| Deeplinks for custom window commands | URL | PARTIAL | `daylayer run <id>` without parameters |
| Virtual desktop open/close/rename by number | Windows | N/A | GNOME manages workspaces itself; switch by number could be added through the companion |
| Focus next/previous window of same app | Windows | PLANNED | WRK-023 window cycling |

### 23. Navigation

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Switch windows: search all open windows, title and app | Command | HAVE | WRK-014, CMD-015 with the companion |
| Window actions without switching (minimise, close, fullscreen, hide) | Action panel | HAVE | Ctrl+K on a window in Switch windows: close, halves, maximise, full screen, minimise, on top, next workspace or screen, restore |
| Search menu bar items of front app | macOS | N/A | Wayland gives no access to other apps' menus; GTK4/Qt apps lost global menus. `doc/18-launcher-research.md` (Paletro row): accessibility bus not researched |

### 24. Hyper Key

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Turn Caps Lock or a modifier into Hyper | Remap | PLANNED | INP-020 key remap (P2). On GNOME the closest is the XKB option `caps:hyper` set in GNOME Tweaks or gsettings, which Daylayer could offer as a setting; not researched |
| Include Shift, quick press action | Options | MISSING | Quick press (tap = Esc) needs key event timing, rule 2 |
| ✦ glyph for Ctrl+Alt+Super shortcuts | Display | MISSING | |
| Diagnostics | Panel | MISSING | |

### 25. Cloud Sync

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Sync quicklinks, snippets, notes, themes, layouts, extensions across devices | Raycast servers, Pro | N/A | No account and no Daylayer cloud (`doc/18-launcher-research.md`) |
| User-controlled sync (own folder or backend) | Not in Raycast | PLANNED | CLP-033, NOT-041. A synced folder plus export file would cover most of it |
| Synced devices list, rename, remove | Device management | N/A | Needs a server |

### 26. Dynamic placeholders

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| `{clipboard}` | Last copied text | HAVE | `site/palette/text.md` |
| `{clipboard offset=N}` | Older entries | HAVE (CLP-028) | From the clipboard history, texts only |
| `{snippet name="..."}` | Nest snippets | HAVE (CLP-028) | Five levels deep at most |
| `{cursor}` | Cursor position after insert | PARTIAL (CLP-028) | Taken out of the text; the caret stays at the end, because GNOME's input method commit cannot move it and key presses are not allowed (ADR 0015) |
| `{date}`, `{time}` | Now | HAVE | |
| `{datetime}`, `{day}` | Date and time, weekday | HAVE (CLP-028) | |
| `{uuid}` | UUID | HAVE | |
| `{selection}` | Selected text | HAVE (CLP-028) | The primary selection, where the desktop offers it: the last text selected, maybe in another app |
| `{argument}` | Ask in search bar | HAVE | One argument in snippets; named blanks in quick links |
| `{argument name= default= options=}` | Named, default, options, up to 3 | HAVE (CLP-028, CMD-030) | The picker asks each in turn; no limit of 3 |
| `{calculator}` | Inline maths | HAVE (CLP-028) | `{calculator 6*7}`, with the palette's calculator |
| `{browser-tab}` | Tab content | N/A | Needs a browser extension; AI-oriented |
| Modifiers `uppercase`, `lowercase`, `trim`, `percent-encode`, `json-stringify`, `raw` | Pipes | HAVE (CLP-028) | Also `json-escape` (no quotes) |
| Date offsets `offset="+2y +5M"` | Offsets | HAVE (CLP-028) | y, M, w, d, h, m, s; `{date+3}` still works |
| Custom date format `format="yyyy-MM-dd"` | Unicode patterns | HAVE (CLP-028) | Unicode patterns turned into Qt's (`EEEE`, `a`, `S`); rarer letters such as `D` are not |
| `locale="fr-FR"` | Locale output | HAVE (CLP-028) | |
| Valid placeholders highlighted in editor | Blue braces | MISSING | |

### 27. Browser extension

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Companion browser extension for AI reading tabs | AI | N/A | AI scope, other agent |
| Search open tabs, history | Through extension | MISSING | Bookmarks read from Chromium profiles (HAVE, `WebSettings.qml`); tabs and history not |
| Search bookmarks | Through extension | HAVE | Chromium-family only, off by default; Firefox MISSING |
| Browser control | AI agent | N/A | AI scope |

### 28. Widgets (root search)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Widget row above results while search is empty | Up to 4 cards | MISSING | NOT-032 and SYS-023 are desktop widget boards, not palette widgets |
| Weather, next event, schedule, now playing, focus, notes widgets | Built-ins | MISSING | Data sources exist for weather (on request), now playing, focus |
| Keyboard: Up into row, Left/Right, Enter, Ctrl+K, Space for media | Navigation | MISSING | |
| Resize, reorder, manage dialog, hide/show | Layout | MISSING | |
| Extension-provided widgets | API | MISSING | Would join the extension protocol (ADR 0005) |

### 29. System commands

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Lock, sleep, restart, shut down, log out | Power | HAVE | `site/palette/system.md` |
| Hibernate | Windows | HAVE (SYS-033) | Where logind allows it |
| Sleep displays (screen off) | Power | MISSING | |
| Show screen saver | Power | MISSING | GNOME has no screen saver; lock covers it |
| Play/pause, next, previous | Media | HAVE | "Now playing" (MPRIS) |
| Mute, volume up/down | Audio | HAVE | |
| Set volume to value / presets 0-100% | Audio | HAVE (SYS-030) | |
| Per-app volume mixer | Windows | MISSING | PipeWire/PulseAudio allows it on Linux |
| Sound output/input device switch | Windows | HAVE | "Sound devices" (SYS-011) |
| Microphone mute | Windows | HAVE | "Mute or unmute the microphone" |
| Camera mute | Windows | HAVE (SYS-031) | GNOME's privacy switch: apps using the camera portal are refused |
| Show desktop | Display | HAVE (SYS-037) | Minimises all windows on the workspace |
| Toggle light/dark | Appearance | HAVE | "Dark appearance" |
| Auto dark mode on a schedule | Windows | PLANNED | SYS-020 theme scheduling; GNOME has Night Light, not auto dark |
| Night light toggle | Windows | HAVE | "Turn on Night light", "Turn off Night light" |
| Open trash, empty trash with warning | Files | HAVE | "Open the trash", "Empty the trash" (asks first) |
| Eject all disks | macOS | HAVE (SYS-034) | "Eject drives": one or all |
| Toggle hidden files in file manager | Files | HAVE (SYS-035) | GTK 4 file chooser key that Files uses |
| Quit all apps (with exclusions) / except frontmost | Apps | HAVE (SYS-039) | No exclusion list |
| Hide all apps except frontmost | Apps | HAVE (WRK-044) | "Hide all other windows" |
| Restart frontmost app | Apps | PARTIAL | Restart from the app's row (CMD-047); no command for the app in front |
| Dismiss notifications | macOS | HAVE (SYS-038) | |
| Wi-Fi list and toggle, Bluetooth list and toggle | Connectivity | HAVE | |
| Airplane mode | Windows | HAVE (SYS-032) | GNOME's rfkill service |
| Power mode | Not in Raycast | HAVE (extra) | power-profiles-daemon |

### 30. Script commands

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Run scripts with metadata header | Script commands | HAVE | CMD-017, AUT-012; reads `@raycast.` headers too (`site/build/script-reference.md`) |
| Title, description, icon (emoji), package name | Metadata | HAVE | |
| Modes: silent, compact, fullOutput, inline (refresh) | Output modes | PARTIAL | silent and "show output"; compact/inline show full output; no refresh interval |
| Up to 3 arguments, text/password/dropdown | Arguments | PARTIAL | Password and dropdown asked as plain text |
| needsConfirmation | Ask first | HAVE | |
| currentDirectoryPath | Working dir | MISSING | Runs in the home folder |
| Create Script Command from a template | Scaffold | MISSING | Docs page `site/build/first-script.md` only |
| Add script directories (several) | Settings | PARTIAL | One fixed folder `~/.local/share/daylayer/scripts` |
| Hotkey and alias per script | Configure | HAVE | |
| Script as fallback command | Fallback | MISSING | No configurable fallbacks |
| Icons as files or URLs | Icon | MISSING | Emoji only |

### 31. Themes

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Built-in theme collection | Curated | PARTIAL | Light, dark, six accent colours (`GeneralPage.qml`) |
| Theme Studio: background colour/gradient, text, support colours | Editor | MISSING | |
| Separate themes for light and dark | Setting | MISSING | |
| Switch Theme command | Command | PARTIAL | "Dark appearance" switches the desktop; no Daylayer theme command |
| Share/import themes as URL or JSON | Sharing | MISSING | |
| Community theme gallery | themes.ray.so | MISSING | |

### 32. Auto Quit

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Quit apps after N minutes in background | Per app, 1-15 min | MISSING | Needs window focus events from the companion; quitting through the app (close request) |
| Skip while recording or media playing, or app frontmost | Rules | MISSING | |
| Enable/disable from app action panel | Action | MISSING | |

### 33. Run (Windows)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Replace Windows Run dialog | Windows | N/A | Linux closest: `> command` (CMD-006) and GNOME's Alt+F2 |
| Run history | History | MISSING | `>` commands keep no history list |
| Custom run commands with alias | Aliases | PARTIAL | Scripts with aliases cover it |

### 34. Games (Windows)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Discover games from launchers | Steam, Epic, GOG... | N/A (Windows) | Linux equivalent: Steam, Lutris, Heroic, Bottles libraries. Steam games already appear as desktop entries; a Game Launcher page is MISSING (`doc/18-launcher-research.md`: community extension) |
| Game mode pauses hotkeys | Foreground detection | MISSING | GameMode (Feral) exists on Linux |
| Auto HDR | Windows | N/A | |

### 35. Wrapped

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Year in review (most used apps, commands) | Local, encrypted | MISSING | Local use counts exist in `PaletteStore`; fits local-first |
| Copy slide as image | Sharing | MISSING | |

## Raycast AI vs Daylayer: feature gaps

Source: Raycast manual (`raycast-manual-full.md`, AI section lines 5328 to 8353, iOS 8353 to 9070, Account/Teams/Enterprise 9070 to 11345, Raycast Agents 11834 to the end). Daylayer state read on 2026-12-22 from `app/launcher/launcher_tools.cpp` (`assistant()`, `askAssistant()`, `askAboutRows()`), `app/qml/settings/AiSettings.qml`, `app/qml/settings/ExtensionCatalog.qml` ("ai"), `site/palette/ai.md`, `doc/modules/ai.md`, `doc/09-progress.md`, `doc/18-launcher-research.md`, `doc/10-security-governance.md`.

### What Daylayer has today (baseline)

- `ask <question>` in the palette, and an **Ask** row under any search (a fallback). One question, one answer. No chat.
- Answerer: Ollama (`ollama run <first model in ollama list>`) or Claude Code (`claude --print --safe-mode --tools "" --strict-mcp-config --no-session-persistence`), picked in **Settings > AI answers** (What is installed / Claude / Ollama / Off).
- The answer comes back whole after the process ends (2 minute limit), shown as plain text in the palette preview ("Thinking..." until then). Enter copies, Esc closes.
- **Ctrl+T** on selected text (PRIMARY selection): 7 fixed tasks (fix spelling, summarise, explain, translate to English, more polite, shorter, write a reply). The text is wrapped as data, not instructions.
- Every row says where the text goes. Nothing is sent before Enter. Claude runs with no tools in an empty folder. Ollama path is not tested.
- Codex is left out on purpose: a code comment says it "can run commands of their own and cannot be told not to".

Legend for "Without subscription?": **Local** = works with Ollama or another local server, **CLI** = the user's own Claude Code / Codex login, **Key** = the user's own API key. "n/a" when the row needs no model.

### 1. Quick AI (ask from the root search)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Ask from root search with Tab | Type a question, press Tab, it is submitted to Quick AI in the same window | PARTIAL | Local, CLI | `ask ...` keyword and an Ask row exist. Tab is taken by "more actions" in Daylayer's palette, so the key needs a decision (Raycast uses Ctrl+K for actions, Tab for AI) |
| Tab with empty search opens empty Quick AI | Fresh prompt | MISSING | Local, CLI | Trivial once there is an AI view |
| Quick AI as fallback command | Unmatched text + Enter goes to Quick AI | HAVE | Local, CLI | The Ask row under any search |
| Quick AI command with empty prompt | Run "Quick AI" from root search | PARTIAL | Local, CLI | `ask` page with placeholder "Type a question, then press Enter" |
| Answer in the same window | Answer replaces the list in the launcher | HAVE | Local, CLI | Shown in the palette preview |
| Streaming answer | Tokens appear as they arrive | MISSING | Local, CLI | Ollama: HTTP `/api/chat` with `stream:true` on localhost, or read `ollama run` stdout as it comes. Claude: `--output-format stream-json` (check flags). QProcess `readyRead` instead of waiting for exit |
| Markdown rendering of answers | Headings, lists, tables rendered | MISSING | n/a | Preview uses `Text.PlainText`; Qt has `Text.MarkdownText` (no new dependency) |
| Code blocks with language, copy button, line wrap toggle | Per-block copy, wrap toggle | MISSING | n/a | Needs a message delegate that splits fenced blocks |
| Enter pastes into the previous app | Primary action paste; can switch to copy | PARTIAL | Local, CLI | Enter copies. Pasting needs the companion input-method path of ADR 0015, which today only allows emoji/clips the user picked; an AI answer the user accepts with Enter is the same shape, so it needs an ADR 0015 amendment |
| Primary action setting (paste / copy) | Settings > Quick AI > Primary Action | MISSING | n/a | Small setting once paste exists |
| Follow-ups (it is a conversation) | Keep typing after an answer | MISSING | Local, CLI | Ollama `/api/chat` takes the message list. Claude: `--resume`/`--continue` needs session persistence, which Daylayer turns off today; or resend the transcript in the prompt |
| Regenerate (Ctrl+R) | Same model again | MISSING | Local, CLI | |
| Regenerate with another model (Ctrl+Shift+R) | Pick model, rerun | MISSING | Local, CLI | Needs a model list first |
| New conversation (Ctrl+N) | Fresh Quick AI chat | MISSING | Local, CLI | |
| Navigate recent Quick AI chats (Ctrl+[ / ]) | Step through history | MISSING | Local, CLI | Needs stored history |
| Dictate a message (Ctrl+M) | Mic into composer | PLANNED (AI-007) | Local | whisper.cpp worker per AI module plan |
| Attach context via `@` / Add Context menu | Focused window, selected text, area, screen | PARTIAL | Local (vision model), CLI | Selected text only, through Ctrl+T. See Screen Awareness |
| Collapsed long messages (Show more) | Messages over 10 lines fold | MISSING | n/a | UI only |
| Ask User Question (multiple-choice card) | Model pauses and offers options | MISSING | Local (tool-capable model), CLI | Needs tool calling. Low priority |
| Auto model with Lightweight/Balanced/Flagship | Raycast routes between its own models | N/A | | Routing between Raycast's paid models. A local "fast / smart model" pair setting is the closest idea |
| Change model mid-conversation | Action Panel > Change Model | MISSING | Local, CLI | |
| Default model per surface (Quick AI, Chat, Commands) | Three defaults, plus reasoning effort | MISSING | Local, CLI | Today: one global answerer, Ollama model = first in `ollama list` |
| Reasoning effort dropdown | Per model that supports it | MISSING | CLI, Key | Claude CLI has an effort/thinking option (check); Ollama `think` for some models |
| Manage Models (enable/disable, details, sort, group) | Model list with speed, intelligence, context | MISSING | Local, CLI, Key | Ollama `/api/tags` + `/api/show` give size, context, capabilities |
| Continue in AI Chat (Ctrl+J) | Move the conversation with history and attachments | MISSING | Local, CLI | Depends on a chat window |
| Auto-new chat after inactivity | 5 min to never | MISSING | n/a | |
| Hide Tab hint setting | Cosmetic | MISSING | n/a | |
| Conversation history combined or separate | Quick AI + Chat history views | MISSING | n/a | |
| Where-it-goes label on every row | (Raycast: not per row) | HAVE | | Daylayer is ahead here: "Stays on this computer" / "Sends it to Anthropic" |

### 2. AI Chat (chat window)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Separate chat window | Own window, beside your work | MISSING | Local, CLI | New QML window like `PickerWindow`; reuse controls |
| Composer: Enter sends, Shift+Enter newline; send key setting | Enter or Ctrl+Enter | MISSING | n/a | |
| Persistent chat history | Sidebar with every chat | MISSING | Local, CLI | Store in `~/.local/share/daylayer/ai` (0700/0600), opt-in like clipboard "keep after restart" (security doc: no content in logs) |
| Edit a previous message and rerun | Pencil icon, or Up in empty composer | MISSING | Local, CLI | |
| Regenerate, new chat | Ctrl+R, Ctrl+N | MISSING | Local, CLI | |
| Zoom (Ctrl +/-/0) | Chat window zoom | MISSING | n/a | |
| Dictate into composer | Mic button, Ctrl+M | PLANNED (AI-007) | Local | |
| Steer or queue follow-ups while streaming | Queue (default) or steer into the current run | MISSING | Local, CLI | Queue is easy; steer needs agent-style runs. Low priority |
| Collapsed long messages | Show more / Collapse | MISSING | n/a | |
| Find in chat (Ctrl+F) | Highlight matches | MISSING | n/a | |
| Ask User Question | Multiple-choice card | MISSING | Local (tools), CLI | |
| Model picker in title bar and `/` menu | Search models, image-capable, reasoning | MISSING | Local, CLI, Key | |
| Creativity (temperature) | None to Maximum | MISSING | Local, Key | Ollama `options.temperature`; Claude CLI has no temperature flag (check) |
| Web search toggle | Model pulls live results | MISSING | CLI (provider search), Key | Claude CLI could be allowed only its WebSearch tool (check flags); otherwise needs a search API key (Brave, Tavily). Network only when the user turns it on |
| Memory across chats | Remembers durable facts | MISSING | Local, CLI | See Personalization |
| Long conversations auto-summarised | "Summarizing chat..." when the context fills | MISSING | Local, CLI | More important for local models with small contexts (Raycast caps local at 64k) |
| Oversized attachments saved to a file, model gets head + path | Automatic | MISSING | CLI | Only useful with file tools |
| Attach files (docs, code, images) | `@` or attach button | MISSING | Local (vision model for images), CLI | Text files: paste into prompt. Images: Ollama `images` field; Claude CLI stream-json input (check) |
| Attach notes | Raycast Notes | MISSING | Local, CLI | Daylayer "note" file `notes.md` could be attached |
| Attach clipboard history item | Pick a clip | MISSING | Local, CLI | Clipboard history exists (CLP-002..007); wiring only |
| Attach browser tab | Needs browser extension | MISSING | Local, CLI | Needs a browser extension Daylayer does not have; skip or plan later |
| Attach focused window / selected text / window / area / screen | Screen Awareness captures | PARTIAL | Local (vision), CLI | Selected text yes. Area/screen: Screenshot portal already used by CAP |
| Attach calendar events (Mac) | Today and upcoming | MISSING | Local, CLI | `core/calendar/` is new in the working tree; could feed this |
| Send to AI commands push into active chat | Reuse chat within inactivity window | MISSING | Local, CLI | |
| Tool use (web search, image gen, terminal, AI Extensions, MCP) | Per-chat tool toggles | MISSING | Local (tool models), CLI | Today Claude runs with `--tools ""` on purpose. See AI Extensions / MCP |
| Tool permissions: Ask / Auto / Always Allow, per chat | Approval cards, allow list | MISSING | Local, CLI | Security doc demands review for risky steps; "Ask" default fits Daylayer |
| Drag generated images out | Drag and drop | N/A | | Image generation runs on Raycast servers |
| Presets in chat (Change Preset) | Instructions + model + tools | MISSING | Local, CLI | |
| Skills, Projects, Automations in chat | See their sections | MISSING | | |
| Pin, rename, archive, delete chats | Sidebar actions | MISSING | n/a | |
| Mark as unread | Sidebar | MISSING | n/a | |
| Recently Deleted (60 days), restore | Soft delete | MISSING | n/a | |
| Delete all chats | Keeps pinned | MISSING | n/a | |
| Copy chat as text | Whole conversation | MISSING | n/a | |
| Branch chat | Continue in a new chat with history so far | MISSING | Local, CLI | |
| Move chat to project (drag) | Drag onto project | MISSING | n/a | |
| Search chat titles and content | Sidebar search | MISSING | n/a | |
| Ctrl+1..9 jump to chat | Hold Ctrl to see numbers | MISSING | n/a | |
| Auto-archive after inactivity | Setting | MISSING | n/a | |
| Always on top | Keep chat above other windows | MISSING | n/a | Wayland gives apps no "keep above"; the GNOME companion can set it (`make_above`), fallback: none |
| Background notifications when a reply finishes | Done / needs confirmation / failed | MISSING | Local, CLI | Daylayer already sends notifications (`launch::notify`) |
| Prevent sleep during AI runs | Setting | MISSING | Local, CLI | Keep awake exists (SYS); inhibit while a run is going |
| Chat history sync across devices | Cloud Sync | N/A | | No Daylayer cloud, no account (decided) |
| Error states: out of credits, rate limit, context too long | Messages with retry | PARTIAL | | "Claude did not answer" + output. Add: "Ollama not running", "no model", "not signed in to Claude", rate-limit text |

### 3. Dictation

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Speech to text anywhere, pasted into the focused app | Hotkey, speak, text pasted | PLANNED (AI-007, AI-026) | Local | whisper.cpp worker (AI module). Paste via companion input method (ADR 0015 needs an amendment for dictated text). Audio via PipeWire, as REC does (ADR 0011) |
| Setup screen (mic permission, hotkey, practice field) | One-screen onboarding | MISSING | n/a | Fits the onboarding work in the UX revamp |
| Toggle hotkey and hold-to-talk | Press again to accept, or hold | MISSING | Local | Hold needs key release: GlobalShortcuts portal has Activated/Deactivated; the companion can report release too (check) |
| Single modifier / double-tap hotkeys | Right Cmd, fn | MISSING | n/a | Not possible through the portal; maybe through the companion |
| Dictation pill (waveform, timer) | Small floating pill | MISSING | n/a | Same overlay style as the recording toolbar |
| 20 minute session limit | Auto-stop | MISSING | n/a | Pick a local limit by RAM/CPU |
| Cleanup of fillers, punctuation, grammar | Automatic | MISSING | Local, CLI | Raw whisper text, then optional pass through the chosen LLM |
| Default rewriting None / Light / Strong | Setting | MISSING | Local, CLI | Three prompts |
| Custom instructions for dictation | Global guidance | MISSING | Local, CLI | |
| App context (frontmost app, field, nearby text) | Improves accuracy | MISSING | Local, CLI | App name/title: companion. Nearby text: AT-SPI over D-Bus (no new library). Never stored |
| Vocabulary (50 words) | Passed to the model | MISSING | Local | whisper.cpp `initial_prompt` takes a word list |
| Add word to vocabulary command | Selected word or argument | MISSING | n/a | |
| Styles (Email, Messaging, custom) per app/site | Auto styling by app | MISSING | Local, CLI | App match from the companion's focused window |
| Dictate to note | Save to Notes | MISSING | Local | Daylayer `note` writes to `notes.md`; easy target |
| Dictate to AI (opens Quick AI / Chat, with focused window) | Voice prompt | MISSING | Local | |
| Dictation history (paste, copy, delete, regenerate) | Local history | MISSING | Local | Keep recordings off by default (security: captures are sensitive) |
| Get last transcription | Command | MISSING | n/a | |
| Statistics (WPM, time saved, words) | On-device | MISSING | n/a | Optional |
| Microphone priority list, system default | Reorder, exclude | MISSING | n/a | REC already lists sound devices |
| Keep microphone warm | Experimental | MISSING | n/a | Not worth it early |
| Language auto or fixed | Setting | MISSING | Local | whisper multilingual models |
| Output action paste / copy / both | Setting | MISSING | n/a | |
| Finish/cancel keys | Enter/Esc or Ctrl+Enter/Ctrl+Esc | MISSING | n/a | |
| Context-aware paste (leading space, capitalisation) | Experimental | MISSING | n/a | Needs text before cursor: the companion keeps only the cursor position by ADR 0015 rule; would need a rule change |
| Auto submit (always / keyword) | Presses Enter after paste | MISSING | n/a | Synthetic key press: blocked by rule 2 unless an ADR; input method can commit "\n" (check) |
| Sound effects, pause/lower/mute media while recording | Settings | MISSING | n/a | MPRIS pause over D-Bus is easy |
| Migrate from other dictation apps | Wispr Flow, Superwhisper... | N/A | | Mac/Windows apps. Linux equivalents (nerd-dictation, Speech Note) could be imported later |
| Cloud transcription (ElevenLabs ZDR) | Server-side | N/A | | Daylayer goes local (whisper.cpp). Optional own-key STT could come later |
| 2,000 free words, then Pro | Paywall | N/A | | No paywall |
| `@dictation` AI extension | Ask about history | MISSING | | Needs tools |

### 4. Screen Awareness

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Send Focused Window to AI (hotkey, double-tap right Ctrl) | Capture app, title, text, selection, screenshot | MISSING | Local (vision model), CLI | Window screenshot: Screenshot portal (whole screen, crop by window rect from the companion). Text: AT-SPI tree of the focused app over D-Bus. Double-tap modifier: companion only |
| Capture pieces: app name + title | From the OS | PARTIAL | | The companion knows the focused window (WRK-001); not wired to AI |
| App content via accessibility | Readable text | MISSING | Local, CLI | AT-SPI; GTK/Qt/Firefox/Chromium expose it, Electron partly |
| Selection (passive, no clipboard) | From accessibility | PARTIAL | Local, CLI | PRIMARY selection works today without touching the clipboard |
| Focused control and its value | Field contents | MISSING | Local, CLI | AT-SPI. Skip password fields (role `password text`) |
| Screenshot of the window | Image attached | MISSING | Local (vision), CLI | |
| Browser page title, URL, content | Needs browser extension | MISSING | | No Daylayer browser extension. Title is in the window title |
| Selected files in the file manager | Finder only | MISSING | Local, CLI | Nautilus exposes selection only through its own extension API; skip |
| Never captures its own windows | Excluded | MISSING | n/a | Easy: capture before showing Daylayer |
| Attachment card showing what was captured | Capture type, included sources | MISSING | n/a | Fits Daylayer's "say where it goes" style |
| Send Selected Text to AI | Selection only | PARTIAL | Local, CLI | Ctrl+T gives 7 fixed tasks; no free question about the selection, no chat |
| Send Screen / Screen Area to AI | Screenshot | MISSING | Local (vision), CLI | Area selection overlay exists in CAP; add an "Ask AI" action to it |
| Send Element to AI | Pick a UI element under the pointer | MISSING | | AT-SPI hit test; low priority |
| Send Window to AI (pick any window) | Screenshot + outline | MISSING | Local (vision), CLI | Portal window pick, or companion |
| `@screen-awareness` AI extension (model decides to look) | Tool | MISSING | Local (tools), CLI | |
| Primary action: Chat or Quick AI | Setting | MISSING | n/a | |
| Capture only on request, nothing stored | Privacy | HAVE (principle) | | Matches Daylayer rules; keep it |

### 5. AI Commands and Quick Fix

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Built-in commands (improve writing, fix spelling, explain, tone professional/friendly, find bugs, summarise webpage, ask about webpage) | Ship ready | PARTIAL | Local, CLI | 7 Ctrl+T tasks: fix spelling, summarise, explain, translate, polite, shorter, reply. Missing: improve writing, friendly tone, find bugs, webpage ones (need page content) |
| Quick Fix (fix text in place with one hotkey) | Replace selection or whole field | MISSING | Local, CLI | Read selection (PRIMARY) or field (AT-SPI), write back through the companion input method (ADR 0015 amendment). Raycast always uses its own AI here; Daylayer can use the local model |
| Prefer selection vs whole field | Setting | MISSING | n/a | |
| Preserve formatting (Slack, Notion) | Experimental | N/A | | Rich text through input method is not possible |
| Create AI Command form | Prompt, name, icon, model, creativity, reasoning, output, highlight changes, tags | MISSING | Local, CLI | Daylayer has "New snippet"-style forms; reuse. AI-028 is close ("constrained AI actions") |
| Placeholders `{selection}`, `{clipboard}`, `{argument name=...}`, date, focused app | Dynamic placeholders | MISSING | Local, CLI | Selection and clipboard are already readable; snippets would share the same placeholder code |
| `@extension` inside a command prompt | Tool use in a command | MISSING | Local (tools), CLI | |
| Output: open in window, or replace selection | Two behaviours | PARTIAL | | Shows in palette; replace needs the ADR 0015 amendment |
| Highlight editing changes (diff) | Shows what changed | MISSING | n/a | Word diff in QML, no model needed |
| Continue the result in chat | From the result window | MISSING | Local, CLI | |
| Default model for AI Commands | One place to change | MISSING | Local, CLI | |
| Search AI Commands; edit, duplicate (Ctrl+D), delete | Manage list | MISSING | n/a | |
| Duplicate a built-in to customise | Built-ins read-only | MISSING | n/a | |
| Tags and filter | Organise | MISSING | n/a | |
| Share command link | raycast.com link | N/A | | Needs Raycast's server; a JSON export covers it |
| Import AI commands from JSON | File import | MISSING | n/a | Import/export as JSON is cheap and fits "no cloud" |
| Each command as its own root-search item with alias/hotkey | Like any command | MISSING | | Daylayer already has aliases and per-command keys (CMD, INP-005); AI commands would inherit them |

### 6. AI Extensions (tools)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| `@`-mention an extension; model picks tools | Chat, Quick AI, root search | MISSING | Local (tool models: qwen, llama3.x), CLI | Needs a tool-calling loop. Ollama supports `tools`. For Claude/Codex, simplest is to give the CLI an MCP config pointing at a Daylayer MCP server (see MCP) |
| Chain several extensions in one prompt | Multiple @ | MISSING | | |
| Built-in tools: calculator, clipboard, files, notes, snippets, quicklinks, calendar, settings, applications, focus, weather, location, terminal, selected text, screen awareness, manual, memory | ~25 built-in | MISSING | Local, CLI | Daylayer already has most of the underlying features (calculator, clipboard history, files, notes, snippets, apps, focus time, weather, settings pages). Exposing them as read-mostly tools is the work |
| `@manual` (ask the manual) | Answers from docs | MISSING | Local, CLI | Daylayer's `site/` docs could be shipped and searched locally |
| `@terminal` runs shell commands | Runs and reasons about commands | MISSING | | Conflicts with rule 3 and "no automatic command execution"; only with approval cards, argv only. Low priority |
| Store with AI-extension category | Filter by tools | PLANNED (ADR 0010) | | Community store is proposed |
| Permissions: Ask / Auto / Always Allow | Global + per chat | MISSING | | Daylayer should default to Ask; read-only tools may run without asking |
| Approval card: Allow / Always allow / Deny, show exact command | Keyboard: Enter, Ctrl+Enter, Esc | MISSING | | |
| Auto-review rules, global allow list | Settings > Tools | MISSING | | |
| Custom instructions per extension | Free text | MISSING | | |

### 7. Automations (scheduled prompts)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Schedule a prompt: once, hourly, daily (days), custom cron | Runs while the app runs | PLANNED (AUT-020) | Local, CLI | In-process timer while Daylayer runs (like reminders, which already come back after restart) |
| Result into a new chat or an existing chat | "Automated by" label | MISSING | | Needs chat history |
| Create with AI / `@automations` | Model drafts it, user confirms | MISSING | Local, CLI | Later |
| Example library | Ready-made starters | MISSING | n/a | |
| Missed runs fold into one run at next launch | Catch-up | MISSING | n/a | Same pattern as reminders |
| Busy chat: wait until idle | Queue | MISSING | n/a | |
| Run now, enable/disable, delete | Manage list | MISSING | n/a | |
| Notifications on finish / needs approval | Background notifications | MISSING | | `launch::notify` exists |
| Rule: AI only runs when the user starts it, automations are the opt-in exception | Privacy doc | MISSING | | Rule 5 (no network the user did not start): a schedule the user created counts as invoked; say so in the ADR or security doc. Local models avoid the question |

### 8. Presets

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Preset = name, icon, model (or inherit), instructions, allowed tools, reasoning | Saved setup | MISSING | Local, CLI | Ollama: system message. Claude CLI: `--append-system-prompt` / `--system-prompt` |
| Built-in "Deep Research" preset | Ships | N/A | | Depends on web search; skip |
| Switch preset in chat (Action Panel, `/` menu) | Change Preset | MISSING | | |
| New chat with preset; preset as root-search item with alias/hotkey | Launch directly | MISSING | | Reuses Daylayer alias/key system |
| Model locked by preset | Picker locked | MISSING | | |
| Import presets JSON; Preset Explorer | ray.so library | MISSING / N/A | | JSON import is cheap; the web library is Raycast's |

### 9. MCP (Model Context Protocol)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Install MCP server (stdio or HTTP), form with command, args, env, URL, headers | Install form | MISSING | Local (tool models), CLI | stdio client = JSON-RPC over a QProcess, argv only (rule 3 ok). For Claude CLI, pass `--mcp-config` instead of `--strict-mcp-config` with nothing |
| Import `mcpServers` JSON (Claude Desktop, Cursor) | Bulk import | MISSING | | Same format Claude Code uses; cheap |
| OAuth (dynamic / static) for HTTP servers | Full flow | MISSING | | Large; later. Tokens in libsecret (already in `07-tech-libraries.md` as a candidate) |
| Manage servers: status Running/Stopped/Error, tool list, logs, start/stop/restart | Command | MISSING | | |
| `@server` mention; "Ask <server>" root item | Scoped question | MISSING | | |
| Custom instructions per server | Free text | MISSING | | |
| MCP tool permissions | Same as extensions | MISSING | | |
| Extensions that bundle an MCP server | Auto-install | N/A for now | | Depends on the store (ADR 0010) |
| Raycast as an MCP server for Claude Code, Codex, Cursor (localhost, token per app) | Shares notes, snippets, clipboard, commands | MISSING | CLI | Worth borrowing early: `daylayer mcp` as a stdio server that talks to the running app over the existing socket. Gives the user's own Claude Code / Codex access to clipboard history, snippets, notes, calculator. Off by default, per-feature switches, read-only first |
| Shared extensions switches, resources (snippets, quicklinks, notes), connected apps with revocable tokens | Settings | MISSING | | stdio needs no token; an HTTP variant would |

### 10. Skills

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| `SKILL.md` folders auto-discovered (`~/.claude/skills`, `~/.agents/skills`, ...) | Catalog of name + description, loaded by tool call | MISSING | Local (tools), CLI | With Claude CLI, the CLI already loads `~/.claude/skills` if Daylayer stops disabling it (check what `--safe-mode` turns off). For Ollama, Daylayer would show the catalog and offer a `load_skill` tool |
| Discover automatically toggle per chat | Setting | MISSING | | |
| `@`-mention a skill | Forces it | MISSING | | |
| Settings list of skills, extra folders, live reload | Watch folders | MISSING | | QFileSystemWatcher |
| Skills not used in AI Commands | Rule | n/a | | |

### 11. Projects

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Group chats under a project with instructions | Sidebar section | MISSING | Local, CLI | |
| Project memory (summary every few hours) | Per project | MISSING | Local, CLI | Runs a model in the background: must be opt-in (rule 5 if a cloud model) |
| Working directory, follows `AGENTS.md` | Default place for file/terminal work | MISSING | CLI | Only meaningful with tools; Claude CLI does this natively when run in that folder (Daylayer runs it in an empty folder on purpose) |
| Project as a root-search item, deeplink | Opens in chat | MISSING | | Daylayer "projects" in AUT open folders in an editor; different thing |
| Move, remove, delete keeps chats | Sidebar | MISSING | | |

### 12. Personalization

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Profile (text about you) sent with every chat | Manual | MISSING | Local, CLI | Easiest personalization; a text box and a system message |
| Memory built from chats every few hours | Automatic summary | MISSING | Local, CLI | Opt-in; local model fine. Store locally, show it, reset |
| View, generate, regenerate, reset memory | Settings dialog | MISSING | | |
| Add to Memory (selected text), "remember this" | In chat | MISSING | | Needs tools for "remember this"; the Add action does not |
| Import from Claude Code / Codex (Agents) | Reads their notes | MISSING | CLI | Idea: read `~/.claude/CLAUDE.md` with consent |

### 13. AI Credits and usage

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Monthly credits, top-ups, plans | Billing | N/A | | Daylayer sells no AI (decided) |
| Cost meter in model picker | Credits per model | N/A | | Could show "local / your account / your key" instead (Daylayer already labels where text goes) |
| `/usage`, per-response credits, low-credits pill | Usage panel | N/A | | |
| Subscription usage windows (5-hour, weekly) for Claude/ChatGPT | Shown in `/usage`, menu bar | MISSING | CLI | Depends on what Claude Code / Codex expose; check. Low priority |
| Usage in the menu bar | Mac only | MISSING | | A GNOME top-bar item would need the companion; low priority |
| Token usage per model (Agents) | Local chart | MISSING | | Optional |

### 14. Local models (Ollama)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Use Ollama models in Quick AI, Chat, Commands | Model picker "Local" section | PARTIAL | Local | Quick ask and Ctrl+T only; first model of `ollama list`; not tested |
| Install a model by name from settings, link to library | `qwen3.8:latest` + Install | MISSING | Local | `ollama pull` with progress (argv, user-invoked download) |
| Detect models pulled by hand, Sync Models | Status line | PARTIAL | Local | Reads `ollama list` each time; no picker |
| Start the Ollama server on demand | Raycast starts it | MISSING | Local | `ollama serve` as a child, or `systemctl --user` if the user installed the service |
| Capabilities from Ollama (vision, tools, thinking) | Read per model | MISSING | Local | `/api/show` returns `capabilities` |
| Delete / disable a local model | Manage Models | MISSING | Local | |
| Remote Ollama host | Ollama Host field | MISSING | Local (LAN) | A user-typed host is a network call the user set up; fine under rule 5 |
| Context cap 64k for local | Reliability | MISSING | Local | Set `num_ctx` explicitly; Ollama's default context is small and silently truncates (check current default) |
| Install Ollama button | Opens download | MISSING | | On Linux: link to the install docs or distro package; never run a curl-pipe script |
| LM Studio / llama.cpp server / other OpenAI-compatible local servers | Via Custom Providers | MISSING | Local | See Custom Providers |
| Model manager for Daylayer's own models (whisper, OCR, embeddings) | (Raycast has none) | PLANNED (AI-017, AI-018) | Local | Signed manifests, sizes, CPU fallback, per AI module |

### 15. Extension models

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Store extensions provide models (Groq, Cerebras, Vercel, Ollama) | Join the picker after "Allow" | N/A for now | | Needs Daylayer's own extension protocol (ADR 0005) and store (ADR 0010). Worth a slot in that protocol later |

### 16. Custom providers (OpenAI-compatible)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| `providers.yaml` with `base_url`, models, abilities | File watched, no restart | MISSING | Local, Key | One OpenAI-compatible `/v1/chat/completions` client (Qt6::Network is already linked) covers Ollama's `/v1`, LM Studio, llama.cpp `llama-server`, vLLM, LocalAI, OpenRouter, Groq, Gemini's OpenAI endpoint and more. Highest value per line of code |
| API key in settings, encrypted, never in the file | Keychain | MISSING | Key | libsecret / Secret Service over D-Bus (candidate already listed, needs approval as a dependency) |
| Abilities: temperature, vision, system message, tools, reasoning | Flags | MISSING | | |
| Tools block (web search via Tavily, Exa, Brave, Jina...) | Opt-in, own keys | MISSING | Key | Later |
| Invalid config badge with the parse error | Settings | MISSING | | |
| Examples: LiteLLM, Bedrock, LM Studio, local agents (OpenClaw, Hermes) | Docs | MISSING | | Daylayer docs could ship the same examples |
| `include_user_email` header | Raycast account email | N/A | | No account |

### 17. Bring Your Own Key

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Keys for Anthropic, Google, OpenAI, OpenRouter | One per provider, verify button | MISSING | Key | Direct from the device (Raycast routes most BYOK through its servers; Daylayer would not) |
| Verify key, link to provider console, enable/disable, delete | Settings rows | MISSING | Key | Verify = one user-pressed request, fine under rule 5 |
| Key icon next to models using your key | Picker marker | MISSING | | Matches Daylayer's "where it goes" labels |

### 18. Bring Your Own Subscription (Claude Code / Codex)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Claude subscription through Claude Code | Sign in with `claude /login`, models in picker | PARTIAL | CLI | Works for one-shot ask and Ctrl+T, no tools, no model choice, no streaming, no history |
| ChatGPT subscription through Codex CLI | `codex login` | MISSING | CLI | Left out because Codex can run commands. `codex exec` has a read-only sandbox mode and an option to skip the git check (check exact flags and whether it can be fully tool-less) |
| Account status row (connected, plan, signed out, not installed), refresh | Settings | PARTIAL | CLI | Settings shows Claude/Ollama choice only; no signed-in check. `claude --version`, and a cheap auth check (check) |
| Finds CLIs in PATH, `~/.local/bin`, npm global | Discovery | PARTIAL | CLI | PATH and `~/.local/bin` today; add npm global prefix and `~/.npm-global/bin` |
| Attachments, reasoning effort, prompt suggestions | Carried over | MISSING | CLI | |
| Tools (AI Extensions, MCP, Skills) with the app as tool host | Raycast hosts tools | MISSING | CLI | Easier route on Linux: let the CLI host tools via `--mcp-config` with Daylayer's MCP server, keep permission prompts in Daylayer through the CLI's permission-prompt hook (check) |
| Web search through the provider | Provider's search | MISSING | CLI | Allow only the CLI's web tool when the user turns web search on |
| Usage limits (5-hour, weekly) | `/usage`, Show Claude Usage | MISSING | CLI | See Credits |
| Pause all subscriptions toggle | Settings | PARTIAL | | "Off" in AI answers |
| Version compatibility message | Too old / too new | MISSING | CLI | Useful: pin a minimum CLI version and say so |
| Gemini CLI (free tier with a Google login) | Not in Raycast | MISSING | CLI | Idea beyond Raycast: a third "own login" option with a free tier (check its non-interactive and no-tools flags) |

### 19. Privacy and security

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| AI runs only when the user triggers it | Principle | HAVE | | Daylayer: nothing sent before Enter |
| Prompts not logged | Principle | HAVE (rule 4) | | Keep chat history out of logs; store it 0600 and opt-in |
| Model providers ZDR, no training | Contracts | N/A | | Provider terms apply to the user's own account; say so per row (Daylayer already names the company) |
| Bring-your-own requests bypass vendor servers | Except Anthropic/Google/OpenAI BYOK | HAVE (by design) | | Daylayer has no server at all |
| Attachments uploaded to vendor servers for history | Default | N/A | | Daylayer keeps them local |
| Opt-in feedback with full thread | Report | N/A | | |
| Disable AI completely | Setting | HAVE | | "Off" / feature switch (ADR 0012) |
| Prompt injection: model output untrusted, no automatic actions | (Raycast: Auto mode reviews) | HAVE (principle) | | Security doc row; Ctrl+T wraps text as data. Keep approval cards for any tool |
| Claude runs with no tools, empty folder | (Raycast: tools on) | HAVE | | Must be relaxed deliberately (ADR) if tools/MCP come |

### 20. iOS (brief)

| Feature | Raycast behaviour | Daylayer status | Notes |
|---|---|---|---|
| iOS app (AI Chat, Notes, Snippets, Quicklinks, Calculator) | Phone app | N/A | Desktop only |
| Raycast Keyboard: Quick Fix, Ask AI with images, Translate, AI Commands, dictation, snippets | Keyboard extension | N/A | Idea worth borrowing: the action row of "Insert / Replace / Copy / Regenerate" on every AI answer |
| Share extension runs AI Commands on shared text | Share sheet | N/A | Linux idea: a `.desktop` "Open with Daylayer" / Nautilus script that runs an AI command on a file |
| Widgets, Control Center, Apple Shortcuts, Action Button | iOS | N/A | Linux analogue: `daylayer ask "..."` / `daylayer run-command <id>` CLI for GNOME custom shortcuts and scripts |
| Start without an account | Anonymous account | N/A | Daylayer never has one |

### 21. Account, billing, Teams, Enterprise (brief)

| Feature | Raycast behaviour | Daylayer status | Notes |
|---|---|---|---|
| Account, plans, billing, credits, top-ups | Paid tiers | N/A | No account, no paywall (decided) |
| Teams shared AI Commands, Presets, Skills, Dictation Styles, private extensions | Org library | N/A | Borrow: plain-file import/export (JSON/`SKILL.md` folders) so a team can share through git |
| Team API keys to deploy custom provider config | CI deploy | N/A | |
| Enterprise: SSO, SCIM, MDM, domain capture, 2FA, IP allow-list | Admin | N/A | |
| Enterprise AI governance: AI toggle, memory control, screen awareness control, provider allow-list, BYOK enforcement, dictation control, MCP allow-list, external agents | Admin policy | N/A | Borrow later: a system-wide read-only config file (`/etc/daylayer/policy`) that can turn AI, screen capture to AI, cloud providers off. Fits Linux fleets; not now |

### 22. Raycast Agents (brief)

| Feature | Raycast behaviour | Daylayer status | Notes |
|---|---|---|---|
| Separate free agents app on the user's Claude/ChatGPT plan | Threads with tools, coding, worktrees | N/A | Out of scope for a launcher. Shows Raycast's own split: launcher AI stays simple, agent work goes to a separate app |
| Three-panel window: sidebar (threads by project, status), thread, side panel (Changes, Outputs, Tasks, Terminal) | Layout | N/A | Borrow for AI Chat: sidebar with status dots (running / needs you), unread marks |
| Mentions of files, connectors, skills, other threads; slash commands `/compact`, `/usage`, `/permissions`, model by `/name` | Composer | N/A | Borrow `/` for model and preset switching, `/compact` for long local chats |
| Permission modes Ask / Auto / Full Access, saved approvals, sandbox domains/folders | Safety | N/A | Borrow the Ask default and "Always allow" saved per tool |
| Use an API key instead of subscription through the CLI with custom Base URL | CLI + key | N/A | Borrow: Claude Code honours `ANTHROPIC_BASE_URL`/`ANTHROPIC_API_KEY`, so "own key" can also go through the CLI (check) |
| Import memory/notes from Claude Code and Codex | Import dialog | N/A | Borrow later for Profile |
| Background notifications with Allow/Deny buttons | Notifications | N/A | GNOME notifications support action buttons |
| Remote access from iPhone | Pairing | N/A | |
| Worktrees, code review, auto-fix PRs | Coding | N/A | |

### 23. AI UI/UX to copy

- **Root search to AI in one key.** Typing a question then Tab sends it to Quick AI in the same window; Tab on empty search opens an empty prompt. Daylayer needs to pick the key (Tab is "more actions" today; Raycast keeps actions on Ctrl+K).
- **Quick AI view.** The list area turns into a conversation: the question at the top, the answer streaming under it, composer at the bottom for follow-ups. Footer shows the model and the primary action ("Paste" / "Copy") with Ctrl+K for more.
- **Answer actions.** Enter = paste into the previous app (or copy), Ctrl+R regenerate, Ctrl+Shift+R regenerate with another model, Ctrl+N new, Ctrl+J continue in chat, Ctrl+[ / ] recent chats. Code blocks get copy + wrap buttons. iOS keyboard adds Insert / Replace / Copy / Regenerate, a good minimal set.
- **Chat window.** Left sidebar: search, Pinned, Projects, Recent, Archived; Ctrl+1..9. Centre: messages with collapsed long prompts, tool-call steps shown inline, approval cards above the composer. Title bar: chat title (double-click to rename) and model picker (with Auto preference). Right "settings sidebar" per chat: preset, model, creativity, reasoning effort, web search, tools, permissions, skills toggle, usage.
- **Composer.** `@` for context and tools (files, clips, notes, window, area, screen, extensions, skills, MCP servers), `/` for model, preset, model preference and `/usage`. Mic button when empty. Attachment cards that can be clicked to see exactly what was captured.
- **Model picker.** Grouped by provider (Local, Claude Subscription, your keys, custom providers) with badges (key icon, Claude/OpenAI logo) and a preview of speed, intelligence, context and cost. Daylayer can swap the cost meter for "where it goes".
- **Dictation pill.** Small floating pill above the current app with waveform and timer; same hotkey to accept, Esc to cancel, hold for push-to-talk.
- **Errors inline with a fix.** "Sign in to Claude" with Provider Settings / Check Connection / Resume buttons; "Invalid providers.yaml" badge with the parse error on hover.
