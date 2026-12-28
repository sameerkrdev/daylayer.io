# Raycast parity

What Raycast does, compared with Daylayer, feature by feature (researched 2026-12-22 from the Raycast manual at manual.raycast.com and 13 Raycast videos; the videos' findings are in [22-raycast-videos.md](22-raycast-videos.md)). The maintainer decided on 2026-12-22 to close these gaps: the palette and settings first, then the missing core features, then AI that works without a subscription.

Status: HAVE (built), PARTIAL, PLANNED (has an ID), MISSING, N/A (needs Raycast's cloud or account, or the OS does not allow it). A missing item gets a feature ID in its module doc when it is built. HAVE means built, not tested by hand.

Update, 2026-12-28: the picker window named in this file is gone. Clipboard history, emoji and snippets are pages of the palette, with Ctrl+P for the list of types or tags.

## Raycast manual vs Daylayer: non-AI gaps

Compared on 2026-12-22. Raycast side: the Basics, Core Features and Power Features sections of `raycast-manual-full.md` (lines 1 to 5323). AI, iOS, Account/Teams/Enterprise and Raycast Agents are left out.

Daylayer side: docs and code in the repository (paths below are relative to it). **HAVE** means the Daylayer docs say it is built. Almost nothing in Daylayer is hand-tested yet (see `doc/09-progress.md`), so HAVE does not mean it was checked on a real desktop.

Status key: HAVE, PARTIAL (exists, parts missing), PLANNED (has a Daylayer ID, not built), MISSING (in no Daylayer doc), N/A (macOS or Windows only, or needs a Raycast account or cloud).

### 1. Quickstart and onboarding

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Getting-started guide | Quickstart page and video: search, action panel, quicklink, hotkey, store, essentials | HAVE | `site/get-started/first-steps.md`, welcome tour `app/qml/settings/WelcomeTour.qml`, Guide page `GuidePage.qml`, "What can I type?" page |
| Tip to set a hotkey (Alt + first letter) | Suggests a simple hotkey scheme | HAVE (CMD-124) | A tip at the foot of the palette suggests one set of keys for your own commands, Ctrl+Alt+Shift and a letter |
| "Try some everyday essentials" | Points to clipboard, calculator, emoji, snippets, windows | HAVE | Try it buttons that type an example into the palette (`SettingsBackend::tryInPalette`), first-steps page |
| Ask the manual from AI (`@manual`) | Manual as an AI source | N/A | AI, other agent's scope |

### 2. Search bar and root search (UI/UX)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Single search bar, focused on open | Type at once | HAVE | `app/qml/palette/Palette.qml`; focus after hotkey measured in `doc/09-progress.md` |
| Contextual placeholder text | Placeholder says what can be searched here | HAVE | `paletteModel.placeholder`, e.g. "Search apps, files and commands, or type a calculation" |
| Compact mode | Only the search bar until you type; collapses on focus loss | HAVE | General, Compact palette; rendered offscreen, not tested by hand |
| Favourites shown as icons in compact mode | Option | HAVE | CMD-099, `Palette.qml`; rendered offscreen |
| Launch apps with fuzzy match | `slk` finds Slack | HAVE | CMD-001, CMD-020, `site/palette/basics.md` ("vsc" finds VS Code) |
| URL detection | Typed URL surfaces open-in-browser; infers https | HAVE | CMD-019; "That is not a web address." handling in launcher |
| Files in root search | Files inline with apps and commands | HAVE | `site/palette/basics.md`; can be turned off in Files settings |
| Shift+Tab to parent folder while browsing | Go up a directory | HAVE | Shift+Tab goes up a folder, Tab into the chosen one |
| Recent files in empty root view | Empty search shows recent files | HAVE (CMD-135) | A "Recent files" group under the recent commands, from the desktop's own list; off at first, for privacy |
| Command arguments inline (up to 3 fields, Left/Right between them, text/password/dropdown) | Fields beside the search text | HAVE (CMD-133) | Beside the search text for scripts, quick links with blanks, AI commands and focus time; text, dots for a secret, or a choice. Tab goes from one to the next |
| Alias + space focuses first argument | Fast argument entry | HAVE (CMD-133) | For every command that takes arguments |
| Search contacts / create contact | Apple Contacts | N/A | macOS only. Linux equivalent (Evolution Data Server address book) MISSING; `doc/18-launcher-research.md` calls it a community extension idea |
| Ranking: exact alias > alias prefix > fuzzy title > subtitle/keywords > frecency | Defined order | HAVE | `doc/modules/cmd.md` ("prioritize exact/alias matches and recency"), `core/palette/fuzzy.cpp`, `PaletteStore::useScore` |
| Per-query learning ("cal" learns Calendar vs Calculator) | Frecency per query | HAVE (CMD-130) | Which result was chosen for a typed word, as counts in the palette's file; not in backups, and "Forget the learned words" clears it |
| Reset ranking | Clear learned frecency for one command | HAVE | Action "Forget that I used it" (`app/launcher/launcher.cpp`) |
| Root search sensitivity Low/Medium/High | Fuzzy strictness setting | HAVE | CMD-094, General, Matching: exact, normal, loose |
| Calendar events at top of empty root | Today's next event | HAVE | CMD-063; from 10 minutes before (a setting) until 10 minutes after the start; not tested by hand |
| System settings panes as results | Each pane a result | HAVE | CMD-014, "pages of the system settings" in `site/palette/basics.md` |
| Raycast settings as results | Search reaches Raycast preferences | HAVE | CMD-103: Themes, Keyboard shortcuts, Guide, Back up or restore and About are commands, and each command opens its feature's page; single settings are not results |
| Colour preview in root search | Hex/rgb/hsl/oklch preview, copy as format | HAVE | Reads and writes hex, RGB, HSL, HWB, Lab, LCH, Oklab and OKLCH (`core/answers/colors.cpp`) |
| Favourites section on top | Pinned items on empty search | HAVE | CMD-009, Ctrl+F |
| Reorder favourites (move up/down) | Cmd+Shift+Up/Down | HAVE | CMD-095, Ctrl+Shift+Up and Down |
| Alias badge next to command | Tag shown in list | HAVE | Alias chip in the row delegate (`Palette.qml`) |
| Hotkey shown on selected command | Keys shown in list | HAVE | As key caps on its row |
| Pop to root after N seconds | Immediately .. 180 s | HAVE (CMD-134) | At once, or after 10 to 180 seconds |
| Show on screen with mouse / active window / primary | Multi-monitor choice | N/A | GNOME Wayland does not let a client choose its position (`doc/09-progress.md`, window placement); with the companion it might, not researched |
| Search history with Up arrow | Cycles through past searches | HAVE | CMD-104, the last 20, in memory only |
| Reset search history setting | Clear stored searches | N/A | Past searches are kept in memory until Daylayer ends |
| Fallback commands (configurable, reorder, add/remove from action panel) | Shown when nothing matches | HAVE (CMD-131) | Move up, move down and turn off from the actions of each; scripts that take a text can be added (CMD-102) |
| Disable command (hide from root) | Per command | HAVE | CMD-096: "Hide from the palette" in the actions, or the switch in the command tables |
| Copy deeplink | URL to run a command | HAVE | "Copy as a command" gives `daylayer run <id>` (`site/build/command-line.md`) |
| Toast / HUD after an action | Short confirmation | HAVE | `statusText` in the palette foot ("Copied", "Saved...") |
| Results grid views (emoji, screenshots) | Grid layout | HAVE | Palette `GridView` for grid pages; picker window grid for emoji |

### 3. Action panel (UI/UX)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Open with Cmd/Ctrl+K | Lists all actions | HAVE | `PaletteActions.qml`; Tab also opens it |
| Enter runs primary action | First action | HAVE | `root.run(0)` |
| Ctrl+Enter secondary action | Second action | HAVE | `root.run(1)` |
| Alt+Enter / Ctrl+Shift+Enter tertiary action | Third action | HAVE | Alt+Enter runs the third action |
| Primary action shown on top, sections below (Favorites, Configure, Deeplink, Manage) | Grouped sections | HAVE (CMD-132) | Favourites, Configure and Manage under headings |
| Search for actions (type to filter) | Fuzzy filter inside panel | HAVE | `PaletteActions.qml`; tested offscreen |
| Keys shown on the right of each action | Shortcut caps | HAVE | Key caps in `PaletteActions.qml` |
| Sub-menus and inline views (e.g. hotkey recorder inside panel) | Nested menus | HAVE (CMD-151) | Open with, moving a window and setting a shortcut open in place in Ctrl+K; Right or Enter, Left or Esc. Not tested by hand |
| Configure Command (set hotkey, set alias, delete them, open settings) | Ctrl+Shift+, | HAVE | CMD-097: "Open its settings", Ctrl+Shift+, |
| Configure extension from panel | Opens extension settings | HAVE | CMD-097, the same action |
| Destructive actions in red | Warns visually | HAVE | And they ask once more |
| Actions by item type (apps, files, events) | Tailored lists | HAVE | Apps and files action tables in `site/palette/basics.md`, `site/palette/files.md`; events CMD-064 |
| Share... action | System share sheet | N/A | No share portal on GNOME; closest is copy file / open with |

### 4. Command aliases and hotkeys (UI/UX)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Alias for any command, app, script, quicklink | Short keyword | HAVE | CMD-022, AUT-014, `site/get-started/shortcuts.md` |
| Alias strict prefix match | Exact and prefix rank first | HAVE | cmd.md ranking; alias matching is not described in detail, not verified in code |
| Multi-word aliases, lowercase, shown with ␣ | Format rules | HAVE (CMD-137) | Several words, in any case; not shown with ␣ |
| Global hotkey for any command | Works outside Raycast | HAVE | INP-005, ADR 0014; portal or companion |
| Set hotkey from action panel | Inline recorder | HAVE | "Set a keyboard shortcut..." |
| Recorder shows keys as caps live | Styled keys | HAVE (CMD-138) | In the settings. In the palette the keys are shown as text |
| Auto-save countdown (~1.5 s) | Saves without Enter | HAVE (CMD-138) | 1.5 seconds after the last key |
| Conflict warning naming the other command, with Overwrite | Red + owner name | HAVE | `CommandTable.qml` names the other command, Daylayer's own shortcuts too, and takes the keys only after asking |
| "Already used by launcher hotkey" error | Can't overwrite | PARTIAL | Same red box only when the companion reports it |
| Clear hotkey (x button / Backspace) | Remove | HAVE | Backspace for none (`ShortcutCard.qml`) |
| Multi-modifier-only hotkeys (Ctrl+Shift) | No regular key | MISSING | GNOME accelerators need a key; would need research |
| Double-tap modifier hotkeys | Cmd Cmd | N/A | Needs reading raw key events; AGENTS.md rule 2 forbids keyboard hooks; GNOME offers no such accelerator. Closest: normal combination |
| Single-tap modifier / left vs right modifier | Right Cmd alone | N/A | Same reason |
| Single key (fn, Win, F13-F18) | No modifiers | PARTIAL | GNOME can bind a lone F13-F24 or Super through the companion's `grab_accelerator`; not documented or tested |
| Physical key vs key equivalent for layouts | Per-key choice | MISSING | Not documented |
| Shortcuts page: full list, search | All commands inline | HAVE | `ShortcutsPage.qml` with search, short name and keys columns |
| Shortcuts page filters by category / "Hotkey set" / "Alias set" / enabled | Filters | HAVE | CMD-087: by feature, with keys, without |
| Suggested hotkeys from usage (Add, Add all, Dismiss) | One-click suggestions | HAVE | CMD-088, `SuggestedKeys.qml`; from five uses on |
| App hotkey action: toggle visibility vs always show | Hide app if in front | HAVE (CMD-136) | Hides the app when it is in front; can be turned off. Needs the companion to know what is in front |

### 5. Keyboard shortcut table (UI/UX)

| Shortcut | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Open launcher hotkey | Cmd/Alt+Space | HAVE | Ctrl+Alt+Space |
| Esc: back, then close | Pops view, closes at root | HAVE | `handleKey` Escape |
| Esc clears search text first | Then closes | HAVE | `Palette.qml` handleKey; tested offscreen |
| Esc behaviour setting (back vs close and pop to root) | Setting | HAVE | CMD-091, General |
| Backspace on empty search goes back | Pop view | HAVE | `Qt.Key_Backspace` pops page |
| Cmd+Esc pop to root | Jump to root | HAVE | Ctrl+Esc; not tested |
| Ctrl+W close window | Close | HAVE | Palette and settings window |
| Ctrl+, open Settings | From the launcher | HAVE | `Palette.qml` |
| Ctrl+Shift+/ open user guide | Opens manual | HAVE | Ctrl+? opens the Guide |
| Up/Down, Enter | List movement | HAVE | |
| Ctrl+Up/Down jump between sections | Section jump | HAVE | `PaletteModel::sectionStart`; keys tested offscreen |
| Alt+Up/Down page jump | Page through results | HAVE | CMD-091 |
| Page navigation keys setting (brackets vs arrows) | Setting | HAVE | CMD-091, General |
| Ctrl+N / Ctrl+P (Emacs) | On by default | HAVE | `handleControlKey` |
| Ctrl+B / Ctrl+F left/right (Emacs) | Grid movement | MISSING | Ctrl+F is favourite in Daylayer |
| Vim bindings Ctrl+J/K/H/L | Optional | HAVE | CMD-091, General; the actions move to Ctrl+Shift+K |
| Ctrl+F favourite | Add to favourites | HAVE | |
| Ctrl+Shift+D disable command | Hide | HAVE | CMD-096 |
| Common item keys: Ctrl+O open, Ctrl+Shift+O reveal, Ctrl+Alt+O open with, Ctrl+Y preview, Ctrl+E edit, Ctrl+I info, Ctrl+D duplicate, Ctrl+. pin, Ctrl+X delete, Ctrl+Shift+X delete all | Shared keys | PARTIAL | Ctrl+Space preview; in the picker Ctrl+P pin, Ctrl+E rename, Delete remove, Ctrl+K actions; the rest are actions without keys |
| Ctrl+C copy / Ctrl+Shift+C copy secondary | Copy keys | PARTIAL | Ctrl+C copies in full preview only |
| Form keys: Ctrl+Enter submit, Tab/Shift+Tab fields | Forms | N/A | Daylayer has no palette forms; it asks one value at a time |
| Alt+1..9 run row by number | Not in Raycast | HAVE (extra) | `Palette.qml` Alt+digit |
| Report bug / request feature keys | Extension feedback | PARTIAL | CMD-098: "Report a problem" opens the issue page; no key of its own, one can be given |

### 6. Import and export

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Export everything to one file | `.rayconfig`, 11 categories | HAVE | CMD-080, `app/backup.cpp`; scripts by name only, clipboard pictures left out |
| Encrypted export with passphrase | 8+ chars | HAVE | CMD-083, through GnuPG when it is installed |
| Export / import snippets as JSON | Separate commands | HAVE (CLP-026) | "Export snippets" writes Raycast's format to Downloads (file 0600); "Import snippets" reads it |
| Export / import quick links as JSON | Separate commands | HAVE (CMD-032) | Raycast's format; `app/launcher/snippets.cpp` |
| Import shortcuts/aliases | Part of the bundle | HAVE | CMD-081, as parts of a backup |
| Scheduled exports, keep last N, skip on battery | Pro | HAVE | CMD-082; does not look at the battery, as a backup is one small file |
| Selective import with category checklist | Pick categories | HAVE | CMD-081, with what each part changes |
| Duplicate handling on import | Skip same link/keyword | PARTIAL | Snippets and quick links: a taken name is skipped and counted (`PaletteStore::importSnippets`) |
| Automatic weekly backups and restore | Safety net | HAVE | CMD-082, off at first |
| Import snippets from Espanso, TextExpander, aText, Alfred | Other tools | HAVE (CLP-053, CLP-070) | Espanso's plain matches, Alfred's JSON files, TextExpander's `.textexpander` and CSV, aText's CSV. Not tried with real TextExpander or aText files. Not tested by hand |
| Migrate from v1 | Raycast-only | N/A | |

### 7. Settings window (UI/UX)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Sidebar with General, Launcher, Shortcuts, Keyboard, Advanced, About, then each extension | Layout | HAVE | Home, General, Shortcuts, Guide, then one page per feature (`SettingsWindow.qml`, `FeaturePage.qml`) |
| Search settings (Ctrl+F) | Find any setting | HAVE | "Search settings" field in `SettingsWindow.qml`; Ctrl+F key not verified |
| Open at login | Toggle | HAVE | "Run at login" |
| Show in menu bar / tray | Toggle | HAVE (CMD-140) | Off at first, and offered only where the desktop has a place for such icons: KDE, or GNOME with an extension such as Ubuntu's AppIndicators. Not tested by hand |
| Launcher hotkey field | Change main key | HAVE | Activation shortcut card, or GNOME Settings without the companion |
| Follow system appearance / light / dark | Theme | HAVE | Theme System/Light/Dark, six accents |
| Interface size (Default, Large, Larger) | Scale everything | HAVE | CMD-089: text, padding and the palette; toolbars keep their size |
| Window mode compact/expanded | Setting | HAVE | General, Compact palette |
| Region: location, temperature unit, currency for the calculator | Setting | PARTIAL (CMD-139) | Temperature unit and own currency, by the computer's language at first. No location: Daylayer does not ask for it |
| Customize search sources (files, contacts) | Toggles | PARTIAL | Files toggle in Files settings, bookmarks in Web settings |
| Escape key closes other windows | Setting | HAVE | CMD-091, General |
| Auto-switch input source on open | For non-Latin layouts | MISSING | Would need IBus/GNOME input source switching; not researched |
| Favicon provider (or none) | Network choice | N/A | Daylayer fetches no favicons, which fits rule 5 |
| Proxy / extra certificate authority | Connection | PARTIAL (CMD-141) | The system's proxy, none, or an HTTP or SOCKS5 address without a login. No certificates of its own: it trusts what the system trusts. Not tested by hand |
| About: version, changelog, feedback | About tab | HAVE | CMD-090, `AboutPage.qml` |
| Per-command enable toggle in extension pages | Hide commands | HAVE | `CommandTable.qml`, on each feature page and under Shortcuts; tested offscreen |
| Per-app alias, hotkey, disable in Applications settings | Inline per app | HAVE | Shortcuts page, Apps filter: short name, keys and switch per app |
| App search scopes (extra folders) | Add folders | HAVE | CMD-093, `AppsSettings.qml` |
| Warnings to restore ("ask before deleting") | Toggles | HAVE | CMD-092, one switch for deleting |

### 8. New in v2 items not covered elsewhere

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Fresh design, compact mode | Liquid Glass redesign | HAVE | macOS-like settings and tokens; Compact palette in General (`paletteCompact`) |
| Files and settings in root search | No separate command | HAVE | Files by name; the pages of GNOME Settings and Daylayer's settings |
| App symlinks in root search | Symlinked apps | N/A | Desktop entries on Linux |
| Sort a folder by date modified / created / name | Dropdown while browsing | HAVE (FIL-080) | See section 14 |
| Auto-excluded build/cache folders with a restore list | Self-learning exclusions | PARTIAL | A built-in list that is on at first, and your own list. No list of what was learned to be left out: Daylayer learns nothing about your files. To get a file back, turn the built-in list off or remove the line |

### 9. Snippets

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Create snippet (name, text) | Form | HAVE (CLP-060) | A form: name, text, keyword, tags (`app/qml/forms/EntryForm.qml`) |
| Multi-line snippet editor | Text area | HAVE (CLP-060) | A text box of any length in the form, with coloured placeholders and an Insert menu |
| Keyword separate from name | Trigger keyword | HAVE (CLP-049) | Finds the snippet first in the picker, and expands in apps when CLP-032 is on |
| Keyword auto-expansion in any app | Type keyword, replaced | HAVE (CLP-032) | Off at first; needs the companion. In apps that report the text around the cursor to GNOME: GTK 4 tested in a headless session, others not. Not in terminals and most X11 or Electron apps ([ADR 0023](adr/0023-snippet-expansion.md)) |
| Expansion mode (immediately / after delimiter keep / discard), expand within words | Settings | HAVE (CLP-032) | At once, or after a space or punctuation, which stays; inside words or not. Discarding the space is not offered |
| Disabled apps for expansion, injection delay, response time, completion sound | Settings | PARTIAL (CLP-032) | A list of apps to leave alone. No delay or response time: the text goes in at once, not key by key, so there is nothing to slow down. No sound |
| Search snippets by name or content | List | HAVE | Snippets tab in the picker (`app/picker.cpp findSnippets`) |
| Paste into the active app | Primary action | HAVE | Typed through the companion input method (ADR 0015), else copied |
| Primary action setting (paste vs copy) | Setting | HAVE (CLP-067) | "Enter on a snippet" in the Everyday tools settings |
| Copy to clipboard action | Secondary | HAVE (CLP-052) | Ctrl+Enter in the picker |
| Edit, duplicate snippet | Actions | HAVE (CLP-052, CLP-060) | Buttons on the picker's card; editing opens the form |
| Pin snippets | Top of list | HAVE (CLP-050) | Star or Ctrl+P in the picker |
| Tags and tag filter | Organize | HAVE (CLP-051) | Type `#tag` in the picker |
| Save clipboard entry as snippet | From history | HAVE | CLP-038 in the clipboard picker (Ctrl+K), and "Save as a snippet" on the text page |
| Snippet length limit 65K | Limit | N/A | No documented limit |
| Delete confirmation | Setting | HAVE (CLP-052) | Always asks: press the bin twice. No setting |
| Ctrl+1..8 quick insert | Keys | HAVE (CLP-052) | In the picker's Snippets tab |
| Library of ready snippets (ray.so/snippets) | Ideas | PARTIAL | A few to copy in the user guide (`site/palette/text.md`). No library in the app |
| Shared team snippets | Teams | N/A | Needs accounts |

### 10. Quicklinks

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Create quicklink: URL, file, folder, deeplink | Form | HAVE (CMD-018, CLP-060) | The same form as snippets, with the address checked |
| `{argument}` with names, up to 3 | Search URLs | HAVE | `{query}` and named blanks (`core/palette/quick_link.h`), last blank takes the rest |
| Argument default values and options lists | `default=`, `options=` | HAVE (CMD-030, CMD-113) | "Fill in its fields..." asks for each blank and lists its options |
| Custom icon / favicon | Auto favicon | HAVE (CMD-110, CMD-155) | An emoji or a letter, or the site's own icon once that is turned on (ADR 0032). Not tested by hand |
| Open With a chosen app | Per link | HAVE (CMD-033) | "Open it with an app..." on a link, from the apps for its scheme |
| Tags and tag filter | Organize | HAVE (CMD-031) | Asked when a link is made or edited; `#tag` on the Quick links page |
| Pin quicklinks | Top of Search Quicklinks | HAVE (CMD-111) | First on the Quick links page |
| Search Quicklinks command | List | HAVE | "Quick links" page |
| Edit, duplicate, copy name/link | Actions | HAVE (CMD-031) | Ctrl+K on a link |
| Hide in root search | Per link | HAVE (CMD-031) | "Leave out of the search"; the Quick links page still lists it |
| Add from library (hundreds) | Ready-made | HAVE | 95 sites with `!` and own sites (`site/palette/web.md`) |
| Autofill from browser tab or clipboard | On create | HAVE (CMD-034, CMD-182) | A copied address is filled in; **New quick link from the browser's tab** takes the tab's title and address, with the browser extension. Not tested in a browser |
| Pass selected text as argument when run by hotkey | Setting | HAVE (CMD-034) | Always, no setting: a link with blanks opened from its row or shortcut takes the selected text, else the copied text |
| Prefer existing browser tab | Focus open tab | N/A | Needs a browser extension or browser automation |
| Show link previews | Preview pane | PARTIAL (CMD-112, CMD-156) | The page's title and the picture it names, once turned on. No picture of the page itself, and none from another host. Not tested by hand |
| Import/export JSON | Commands | HAVE (CMD-032) | |
| Shared quicklinks | Teams | N/A | |

### 11. Clipboard history

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| History of text, images | Kinds | HAVE | CLP-002, CLP-003 in part; needs the companion for all copies |
| Files kind | Copied files | HAVE | CLP-003: `text/uri-list` of local files, shown with paths, copied back as files; Files filter |
| Links, emails, colours as kinds | Detected kinds | HAVE (CLP-064) | Links, which has emails too, Colours, Pictures, Files and Text |
| Filter by type (Ctrl+P) | Dropdown | HAVE | Segmented filter in the picker; Ctrl+P is pin in Daylayer |
| Search entries | Text search | HAVE | CLP-005 |
| Enter pastes into active app | Paste | HAVE | Types text through the input method with the companion; pictures copied |
| Primary action setting (paste vs copy) | Setting | HAVE | CLP-035; Ctrl+Enter does the other |
| Keep every original format, "Paste as..." rich/plain/HTML/RTF | Formats | HAVE (CLP-061) | HTML and RTF of texts, besides the plain text; pictures as PNG. Copying gives all of it back; Ctrl+K has "Copy as plain text" and "Copy its HTML". Typing into an app is always plain, as an input method carries no formatting. Other formats, such as an office app's own, are not kept |
| Paste as plain text / prefer plain text | Strip formatting | HAVE | Enter types plain text; "Copy as plain text" in Ctrl+K |
| Group multiple files/items copied at once | One entry | HAVE (CLP-003) | Files copied together are one entry |
| Rename entry | Ctrl+E | HAVE | CLP-036 |
| Edit content before paste | Action | HAVE | CLP-037, Ctrl+K, Edit, then paste |
| Pin entry | Ctrl+. | HAVE | CLP-004, Ctrl+P |
| Delete entry | Ctrl+X | HAVE | Delete key |
| Delete entries from last 5/15/30 min, 1/24 h | Bulk by time | HAVE | CLP-039: last 5 min, 1 h, 24 h, with a second Enter |
| Delete all | Ctrl+Shift+X | HAVE | "Clear all, but the pinned clips" |
| Pause history | | HAVE | Pause until pressed again or Daylayer ends |
| Keep history for 1 day .. unlimited | Retention | HAVE | CLP-014: clips kept and days kept, 0 = no age limit |
| Persist across restarts | Implicit | HAVE | "Keep it after a restart", off at first, 0700/0600 files |
| Encrypted on disk | Encrypted DB | HAVE (CLP-072) | AES-256-GCM with the key in the desktop's keyring ([ADR 0031](adr/0031-encrypted-clipboard-history.md)). Not tested by hand |
| Copy text from image (OCR) | On-device | HAVE (AI-001 to AI-004, CAP-020) | With Tesseract, if installed. From the screen, screenshots, the clipboard history, picture files and the image editor; tested with stand-ins, not with the real programs |
| Text recognition of copied images for search | Fast/Accurate | HAVE (AI-005) | Off at first; one speed; tested with stand-ins, not with the real programs |
| Copy text from QR code in an image | Decode | HAVE (AI-016) | QR codes and barcodes with zbarimg, if installed; a link is shown before it is opened; tested with stand-ins, not with the real programs |
| Save entry as snippet | Action | HAVE | CLP-038 in the picker, and the text page |
| Disabled applications (don't record) | Per app | HAVE | CLP-027: list of app names or ids; needs the companion; password-manager copies left out (CLP-015) |
| Source app per entry | Shown | HAVE | CLP-041, CLP-042; needs the companion (new extension after a logout) |
| Update history after action (move to top) | Setting | HAVE (CLP-066) | "Move a used clip to the top", off at first |
| Show link previews / favicons | Setting | PARTIAL (CLP-065, CMD-156) | The title from the bookmarks, or title and picture from the page once turned on. No icon in the history. Not tested by hand |
| Paste sequentially, reset sequence, newline option | Paste older items one by one | HAVE (CLP-040, CLP-063) | One after another, or several together with a line end between them |
| Share... action | Share sheet | N/A | GNOME has no share sheet or share portal |
| Universal Clipboard | Apple devices | N/A | macOS only; KDE Connect / GSConnect is the Linux equivalent |
| Multi-select and concatenate | Not in Raycast | HAVE (CLP-063, CLP-017) | Shift+Enter gathers clips, Enter pastes them, one per line |
| Clipboard history hotkey | Own hotkey | HAVE | Ctrl+Alt+V, own picker window at the text cursor |
| `{clipboard offset=N}` placeholder | Older entries | HAVE (CLP-028) | See placeholders |

### 12. Notes

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Floating notes window toggled by hotkey | One window | HAVE (NOT-050) | "Show or hide notes"; stays over others with the companion (`app/notes.cpp`) |
| Create note / create daily note | Commands | HAVE (NOT-063, NOT-066) | "New note", "Today's note"; `note an idea` still adds a line to `Daylayer notes.md` |
| Search notes by title and content | Command | HAVE (NOT-052, NOT-063) | In the palette and in the window (Ctrl+P) |
| Markdown shortcuts, `/` menu, format bar, Ctrl+B etc. | Editing | HAVE (NOT-055 to NOT-057) | The signs show in the line with the cursor (NOT-090); a setting shows them always |
| Headings, code block, quote, lists, task lists, strikethrough, links | Formats | HAVE (NOT-055, NOT-056) | `core/notes/note_text.cpp` |
| Toggle task with Ctrl+Enter | Checklists | HAVE (NOT-059) | |
| Inline emoji with `:` in notes | Picker | HAVE (NOT-072) | After two letters |
| Images in notes (add, paste, drag) | Up to 20 MiB | HAVE (NOT-065, NOT-070) | Chosen, pasted or dropped. A pasted picture is saved in `pictures` beside the notes. Shown in the text when alone on a line, else under it (NOT-098) |
| Reorder list items by drag / keys | List editing | HAVE (NOT-058, NOT-071) | By the grip left of an item, or Alt+Up and Alt+Down. Not tested by hand |
| Many notes as a stack, browse, back/forward Ctrl+[ ] | Navigation | HAVE (NOT-052, NOT-067) | Ctrl+P, Ctrl+[ and Ctrl+] |
| Pin notes, Ctrl+0..9 to open pinned | Pinning | HAVE (NOT-053) | Ctrl+1 to Ctrl+9; no Ctrl+0 |
| Delete with Recently Deleted and restore | Trash | HAVE (NOT-054, NOT-073) | "Recently deleted notes" lists those in the trash of the home folder and puts them back |
| Zoom content | Ctrl +/- | HAVE (NOT-061) | |
| Copy / export as Markdown or HTML | Export | HAVE (NOT-062) | Exports go to Downloads; plain text too |
| Escape key loses focus setting | Setting | MISSING | |
| Cloud sync of notes | Pro | PLANNED (own way) | NOT-041 optional user-controlled backup/sync |

### 13. Focus

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Start focus session with goal and duration | Form | HAVE (SYS-051) | Typed: `50 write the report`; "no limit" or a goal alone has no end |
| Block apps | Quit blocked apps | HAVE (SYS-036) | Apps listed in Focus settings are quit when focus starts and whenever they start (companion), and the palette does not start them |
| Block websites | Block page | HAVE (CMD-183, CMD-184) | With Daylayer's browser extension: a list or all but the list, a block page, a pause after a wait. Not in private windows. Not tested in a browser |
| Allow mode (block everything except) | Mode | HAVE (SYS-053) | |
| Focus categories (built-in, custom) | Reusable groups | HAVE (SYS-052) | |
| Floating focus bar / move to menu bar | Countdown | HAVE (SYS-056) | Floating bar only, not in the top bar |
| Pause, resume, edit, complete, toggle commands | Control | HAVE (SYS-050) | |
| Snooze a blocked app, snooze duration setting | Escape hatch | HAVE (SYS-055) | |
| Sleep-aware sessions, 24 h max | Behaviour | HAVE (SYS-050) | |
| Deeplinks `focus/start?...` | Automation | HAVE (SYS-070) | `daylayer run focus.start time=50 goal="write the report"`. No list of apps in it |
| Natural-language duration ("until 4:30pm") | Duration | HAVE (SYS-051) | |
| Restore apps quit by focus | Setting | HAVE (SYS-057) | |
| Pomodoro rounds and breaks | Not in Raycast core | HAVE (SYS-054, NOT-030) | `4x25/5` |

### 14. File search

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Search by file name from root search | Inline | HAVE | CMD-002, `app/launcher/file_index.cpp` |
| Search Files command with details panel (metadata) | Wider view | HAVE (FIL-066, FIL-067) | "Search files" page with a type filter (Ctrl+P); the Ctrl+Space preview lists name, where, kind, size, dimensions, created, modified |
| Empty Search Files shows recent files | Recent list | HAVE | "Recent files" page |
| Type a path to open it | Path command | HAVE | `~/` and `/` browsing |
| Tab into a folder, Shift+Tab up | Path browsing | HAVE (FIL-074) | `PaletteModel::pathStep`; needs the palette window to call it on Tab |
| Re-index now | Command | HAVE (FIL-072) | "Read the file names again" |
| Sort a folder by date modified / created / name | Dropdown | HAVE (FIL-073, FIL-080) | Name, date changed or date created, in Settings or with Ctrl+K while browsing |
| Index home by default, hidden excluded | Defaults | HAVE | Hidden files left out at first since 2026-12-28 |
| Respect `.gitignore`, `.ignore`, own ignore file | Ignore files | HAVE (FIL-068) | `.ignore`, `.daylayerignore` and `~/.config/daylayer/ignore`; `.gitignore` is not read, so files of Git projects stay findable |
| Exclude from index action (writes ignore file) | One action | HAVE (FIL-069) | "Leave out of the search" |
| Search scopes (add folders, drives) | Setting | HAVE (FIL-070) | Home plus mounted drives and "Also search" folders, or the whole computer |
| Ignore patterns | Globs | HAVE | "Also leave out" (name, path, `*.log`) |
| Include hidden files toggle | Setting | HAVE (FIL-071) | "Hidden files" in Settings, off at first |
| Index network and removable drives | Toggle | HAVE (FIL-082) | "Mounted drives" switch. A network folder is searched when its path is under "Also search"; not on its own, as reading names over a network is slow |
| Keep files from removed volumes | Toggle | MISSING | Not worth it: Daylayer reads names when you search and keeps no index, and a file on a drive that is gone cannot be opened |
| Content search via OS index | Spotlight / Windows Search | HAVE | "Search inside files" through GNOME's index (Tracker/LocalSearch) |
| Reset file search settings | Reset | HAVE (FIL-083) | "Start again" on the Files page, with a second press |
| Low disk space block | Safety | N/A | Daylayer reads names on demand, no large index stated |
| Actions: open, open with, reveal, copy path, trash | Basics | HAVE | `site/palette/files.md` |
| Open in terminal (folders) | Action | HAVE | "Open a terminal here" |
| Save file as quicklink | Action | HAVE (FIL-075) | "Save as a quick link" on any file or folder |
| Duplicate file | Action | HAVE | "duplicate" in files actions |
| Toggle hidden files action | Action | HAVE (FIL-081) | Ctrl+K while browsing, until Daylayer ends |
| Force re-index action | Action | HAVE (FIL-072) | "Read the file names again" |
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
| Restart application | Action | HAVE (CMD-047, WRK-059) | Companion; also "Restart the app in front" |
| Uninstall application | Action | HAVE | "Uninstall..." (not tested); "Find leftover files..." lists its settings and cache folders to trash (CMD-049) |
| Open with arguments | Not core in Raycast | HAVE (extra) | CMD-023 |
| Run as administrator / different user | Windows | N/A | Linux equivalent would be pkexec; conflicts with "no silent privilege escalation" |
| Show info / package contents / bundle id | macOS | N/A | |
| App search scopes and deep search | Extra folders | HAVE (CMD-120) | "Also look for apps in": `.desktop` files and AppImages in folders you add. Those folders only, not folders inside them |
| Alternate app names / keywords | `iCal` finds Calendar | HAVE | The `Keywords` and `GenericName` of the app's `.desktop` file, in your language, and your own alias |

### 16. Extensions and store

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Built-in extensions turned on/off | Store and settings | HAVE | ADR 0012; 15 built-in features (`ExtensionCatalog.qml`, `HomePage.qml`) with search and On/Off filters |
| Store of community extensions | Install thousands | PARTIAL (CMD-026, AUT-037, AUT-038) | Written, not tested by hand. The store is not open: it needs the public repository, an address and a key ([store/](../store/README.md)). Until then extensions come from a folder |
| Store filters: installed, outdated, widgets, category | Navigation bar | PARTIAL (AUT-038) | All, installed, updates and a search. No categories |
| Extension detail page (description, commands, screenshots) | Listing | HAVE | Feature pages with pictures, what to type, network use, settings (`FeaturePage.qml`) |
| Automatic updates, check for updates, version history | Background updates | PARTIAL (AUT-023, AUT-038) | Updates are listed when you open the store and installed on request, with new permissions. Not in the background (rule 5); no version history |
| Create your own (SDK) | React/TS API | HAVE (CMD-027, AUT-030 to AUT-040) | Any language over JSON lines, with modules for Python and Node ([ADR 0033](adr/0033-extension-protocol.md)). Not tested by hand. Raycast's own extensions do not run |
| Disable / uninstall extension from sidebar right-click | Actions | HAVE (AUT-038) | A switch per feature, command and extension; Uninstall on the store page |
| Extension preferences (tokens, defaults) | Per extension | HAVE (AUT-034) | From the manifest; tokens in the keyring. Not tested by hand |

### 17. Translate

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Translate command with live source/target panes | Built-in, Pro | HAVE (CMD-114, CMD-158) | Both texts side by side. Live offline, or with MyMemory once turned on. Not tested by hand |
| Detect language, word/char counts | In view | HAVE (CMD-116) | Guessed on this computer from the script and common words, and shown as a guess; characters and words of both texts |
| Language pickers, swap languages | Actions | HAVE (CMD-114) | With a search, and Ctrl+Shift+S swaps |
| Inline translation `hello in german` | Root search | HAVE (CMD-044) | Asks MyMemory (mymemory.translated.net, free, no key) on Enter only |
| Copy / paste translation, copy source | Actions | HAVE (CMD-114) | Paste with the companion (ADR 0024), else copy |
| Default source and target languages | Settings | HAVE (CMD-044) | Web settings, "Translate from" and "Translate into" |
| Use selected text as source on hotkey | Setting | HAVE (CMD-114) | The window starts with the selected text, also from its own shortcut. No setting |
| Custom translate commands with fixed pairs | Commands | HAVE (CMD-115) | "Save this pair as a command" |
| Local/offline translation | Not in Raycast | HAVE (CMD-157) | With Argos Translate, which the user installs. Not tried with the real program. Not tested by hand |

### 18. Emoji and symbols

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Search emoji and symbols by name | Grid | HAVE | CMD-012, picker window, Ctrl+Alt+E |
| Category filters | Navigation bar | HAVE | Emoji by Unicode group, symbols group |
| Paste into active app | Enter | HAVE | Input-method typing with the companion (ADR 0015), else copy |
| Copy to clipboard action | Ctrl+Enter | HAVE | Ctrl+Enter and Ctrl+K, Copy |
| Paste and keep window open | Action | HAVE (CMD-126) | Shift+Enter gathers emoji and the window stays; Enter puts all of them in. The window cannot stay open after typing, as the app must have the keyboard to take the text |
| Default skin tone | Setting | HAVE | Hand button, remembered |
| Per-emoji skin tone (paste/copy with tone...) | Submenu | HAVE | CLP-047, in Ctrl+K; the default tone stays |
| Copy Unicode code point | Action | HAVE | CLP-048, also the name |
| Pin emoji | Top of grid | HAVE | CLP-045, Ctrl+P, first in the clock group |
| Frecency ordering | Recent first | HAVE | CLP-044: clock group and search order |
| Custom keywords per emoji | Edit keywords | HAVE | CLP-046 |
| Column count / grid size | 6-10 columns, Ctrl +/- | HAVE (CMD-125) | 6 to 12, Ctrl+Plus and Ctrl+Minus |
| AI results (meaning search) | AI | N/A | AI scope |
| `:` inline autocomplete in own text fields | Raycast UI only | MISSING | Not worth it: Daylayer's own text boxes are few and short, and Ctrl+Alt+E works in them too |
| `:` in any app | Not even Raycast does it | N/A | `doc/18-launcher-research.md`: not possible without reading keys |
| Replace system emoji picker (Super+.) | Hotkey | PARTIAL | Any keys can be set. GNOME gives Super+. to IBus, and Daylayer does not change another program's keys; free it in IBus's preferences first. Not tested |

### 19. Calendar

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| My Schedule list (next meeting summary, days, weeks, months) | Command | HAVE | CMD-062; next meeting, then day by day for 60 days; no week or month sections. Not tested by hand |
| Next event at top of root search, Enter joins | Root search | HAVE | CMD-063 |
| Join conference link (15 providers) | Detect links | HAVE | CMD-064; 16 link hosts, opened in the browser, which hands them to an installed app |
| Create event | Form | HAVE (CMD-066, CMD-142) | One line of text: `Lunch tomorrow 13:00; Cafe Roma; sam@example.com; notes: bring the plan` |
| Accept / decline, block time, email attendees, copy availability | Actions | PARTIAL | Email (CMD-064) and copy free times (CMD-067); New event blocks time. No accept or decline: the calendar app does it |
| Enabled calendars setting | Choose calendars | HAVE | CMD-060; also `.ics` files (CMD-061) |
| Auto-join meetings, camera preview, auto-transcribe | Automation | PARTIAL | A reminder with Join (CMD-065, off at first). Daylayer never joins by itself; the others are not built |
| Menu bar agenda | Next event in menu bar | PARTIAL (NOT-081) | The next meeting in GNOME's top bar through the companion, without a menu. Not tested by hand |
| Default calendar app | Setting | HAVE | The desktop's own default app for calendar files is used |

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
| Weather in root search | Card | PARTIAL (CMD-123) | Now, the next hours with the chance of rain, and five days. No "here": that needs the location, which Daylayer does not ask for |
| Flight tracker | Card | MISSING | The maintainer said no ([progress](09-progress.md)) |
| Travel time | macOS | N/A | macOS Maps only |
| Stock prices | Card | MISSING | The maintainer said no ([progress](09-progress.md)) |
| Colour conversion to oklch/lab/lch/hwb/cmyk/hsv | Formats | HAVE (CMD-035) | All nine formats, read and written; one row per format, Enter copies it |
| Colour ops: lighten, darken, mix, invert, complementary, opacity `at 50%` | Colour maths | HAVE (CMD-035) | Also saturate, desaturate, grey |
| Contrast check `contrast #fff on #000` | WCAG rating | HAVE (CMD-035) | Ratio and AA/AAA rating |
| Show history (3 months) | History | HAVE | "Calculator history", CMD-024; pins saved (CMD-043), the rest in memory until Daylayer ends |
| Put answer in search bar, swap units, refresh currencies | Actions | HAVE (CMD-042) | Ctrl+K on an answer |
| Copy unformatted answer, copy question and answer | Keys | HAVE (CMD-042) | Enter copies without grouping commas; "Copy as shown" and "Copy the question and answer" in Ctrl+K |
| Paste answer into active app (Ctrl+Enter) | Paste | HAVE (CMD-118) | Ctrl+Enter, "Paste into the app", with the companion and a text box to type into (ADR 0024) |
| Syntax highlighting of expressions | Colours | MISSING | Not worth it yet: Qt's one-line text field cannot colour parts of its text, so the palette's search field would have to be replaced, with the risk of breaking typing in it |
| Decimal separator from locale | System | HAVE (CMD-117) | As the computer's language, or your choice. `1,5` is one and a half; `1,234` stays a thousand |
| Dictionary `define` | Not in Raycast core | HAVE (extra) | dictionaryapi.dev on request |

### 21. Screenshots (Search Screenshots)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Search screenshots and recordings in a grid | Command | HAVE (CAP-052) | "Screenshots and recordings" grid, newest first, with thumbnails |
| OCR text search with `text:` | Filter | HAVE (AI-005) | Off at first; tested with stand-ins, not with the real programs |
| `name:` and `date:` filters | Filters | HAVE (CAP-052) | `date:today`, `date:yesterday`, `date:week`, `date:month`, `name:` |
| Paste latest screenshot command | Command | PARTIAL (CAP-046) | It copies. A picture cannot be typed: an input method carries only text, and pressing Ctrl+V for the user is not allowed (rule 2) |
| Column count | 3-6 | HAVE (CMD-150) | Three to six, in settings or with Ctrl and + or -. Not tested by hand |
| Search scopes incl. other tools' folders | Folders | HAVE (FIL-084, CAP-047) | "Also list pictures and videos from" on the Screenshots page |
| Include all media | Toggle | HAVE (FIL-084) | PNG, JPEG, WebP, GIF, MP4, WebM, MKV and MOV in the folders you add |
| Storage duration with pinned kept | Retention | HAVE (FIL-085, CAP-060, CAP-061) | By itself after 7, 30 or 90 days once turned on, to the trash, with "Keep it". Not tested by hand |
| Copy text from image | Action | PLANNED | CAP-020 |
| Capture tool itself | Not a Raycast core feature | HAVE (extra) | Daylayer's own capture, editor, scrolling capture |

### 22. Window management

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Halves, quarters, thirds, two thirds, centre | Commands | HAVE | WRK-007 with the companion (`site/palette/windows.md`) |
| Maximise, full screen, minimise | Commands | HAVE | |
| Restore previous size and position | Command | HAVE (WRK-043) | "Restore the size before tiling", in memory; also after dragging |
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
| Grid overlay to pick a region | macOS | HAVE (WRK-090) | A grid of 12 by 8 cells, with the mouse or the keyboard ([ADR 0028](adr/0028-tiling-in-the-companion.md)). Not tested by hand |
| Window gaps, screen gaps | Settings | HAVE (WRK-042) | One gap for both |
| Left/Right half cycles sizes or moves between screens | Setting | HAVE (WRK-039) | Cycles 1/2, 2/3, 1/3; does not move to the next screen |
| Presets from other window managers | Setting | HAVE (WRK-058) | Rectangle and Magnet, Spectacle, Windows |
| Custom commands (size, position, offsets) | Create Command | HAVE (WRK-050, WRK-051) | |
| Layouts: up to 8 apps per display with arguments | Create Layout | HAVE (WRK-053, WRK-055) | Up to 32 windows; called workspaces here. Places are typed or saved from what is open |
| Save current layout | Read windows on screen | HAVE (WRK-054, WRK-079) | The current desktop; also into a workspace that is there |
| Other windows: minimise or close | Layout option | HAVE (WRK-056) | |
| Duplicate built-in command as custom | Action | HAVE (WRK-052) | |
| Deeplinks for custom window commands | URL | HAVE (WRK-091) | `daylayer run window.set size=50%x100% place=right screen=2`. Not tested by hand |
| Virtual desktop open/close/rename by number | Windows | PARTIAL (WRK-112, WRK-113, INP-125) | Go to desktop 1 to 9, or take the window there; names in Settings, Desktops; close and reorder in the overview by mouse. Not tested by hand |
| Focus next/previous window of same app | Windows | HAVE (WRK-057) | |
| Tiling by mouse, layouts in the top bar, small desktops, hot corners | Not in Raycast | HAVE (extra) | WRK-100 to WRK-118 with the companion. Not tested by hand |
| Touchpad gestures of the user's choice | Not in Raycast | HAVE (extra) | INP-100 to INP-108 with the companion. Not tested by hand |
| Shortcuts of two steps, such as Super+W then T | Not in Raycast | HAVE (extra) | INP-120 to INP-124 with the companion, for every command. Not tested by hand |

### 23. Navigation

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Switch windows: search all open windows, title and app | Command | HAVE | WRK-014, CMD-015 with the companion |
| Window actions without switching (minimise, close, fullscreen, hide) | Action panel | HAVE | Ctrl+K on a window in Switch windows: close, halves, maximise, full screen, minimise, on top, next workspace or screen, restore |
| Search menu bar items of front app | macOS | N/A | Wayland gives no access to other apps' menus; GTK4/Qt apps lost global menus. `doc/18-launcher-research.md` (Paletro row): accessibility bus not researched |

### 24. Hyper Key

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Turn Caps Lock or a modifier into Hyper | Remap | HAVE (SYS-059) | Caps Lock only, through GNOME's `caps:hyper` option. Keys with Hyper need the companion; the portal has no name for it |
| Include Shift, quick press action | Options | MISSING | Quick press (tap = Esc) needs key event timing, rule 2 |
| ✦ glyph for Ctrl+Alt+Super shortcuts | Display | HAVE (CMD-146) | For Ctrl+Alt+Shift+Super and Hyper |
| Diagnostics | Panel | HAVE (SYS-080) | Settings, Diagnostics. Not tested by hand |

### 25. Cloud Sync

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Sync quicklinks, snippets, notes, themes, layouts, extensions across devices | Raycast servers, Pro | N/A | No account and no Daylayer cloud (`doc/18-launcher-research.md`) |
| User-controlled sync (own folder or backend) | Not in Raycast | PARTIAL | CMD-082: scheduled backups to a folder that another program syncs, restored by hand. CLP-033 and NOT-041 stay planned |
| Synced devices list, rename, remove | Device management | N/A | Needs a server |

### 26. Dynamic placeholders

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| `{clipboard}` | Last copied text | HAVE | `site/palette/text.md` |
| `{clipboard offset=N}` | Older entries | HAVE (CLP-028) | From the clipboard history, texts only |
| `{snippet name="..."}` | Nest snippets | HAVE (CLP-028) | Five levels deep at most |
| `{cursor}` | Cursor position after insert | PARTIAL (CLP-028) | Taken out of the text. The caret stays at the end: GNOME's input method cannot move it, and key presses are not allowed (ADR 0015) |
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
| Valid placeholders highlighted in editor | Blue braces | HAVE (CLP-060) | In the form: coloured when they will be filled in, red and underlined when not, with a line that names the wrong ones |

### 27. Browser extension

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Companion browser extension for AI reading tabs | AI | HAVE (AI-220 to AI-222) | The page in front, when the user asks. Loaded by hand, in no store yet. Not tested in a browser |
| Search open tabs, history | Through extension | HAVE (CMD-119, CMD-181) | Open tabs with Daylayer's browser extension. History, once turned on, from a copy of the browsers' files with the `sqlite3` program. Tabs not tested in a browser |
| Search bookmarks | Through extension | HAVE | Chromium-family only, off by default; Firefox MISSING |
| Browser control | AI agent | N/A | AI scope |

### 28. Widgets (root search)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Widgets on the desktop itself | None | HAVE (NOT-120 to NOT-141) | Through the GNOME companion, off at first. Not tested by hand |
| Widget row above results while search is empty | Up to 4 cards | HAVE | CMD-070; off at first; hidden in the compact palette until Down. Not tested by hand |
| Weather, next event, schedule, now playing, focus, notes widgets | Built-ins | HAVE (CMD-071 to CMD-076, CMD-143, CMD-144) | Next event, today, now playing, focus, reminders, weather, a clock elsewhere, the last note |
| Keyboard: Up into row, Left/Right, Enter, Ctrl+K, Space for media | Navigation | HAVE | CMD-070; no Ctrl+1 to Ctrl+9 for items in a card |
| Resize, reorder, manage dialog, hide/show | Layout | PARTIAL | Order and choice on the Cards page; cards share the width equally |
| Extension-provided widgets | API | MISSING | Would join the extension protocol (ADR 0005) |

### 29. System commands

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Lock, sleep, restart, shut down, log out | Power | HAVE | `site/palette/system.md` |
| Hibernate | Windows | HAVE (SYS-033) | Where logind allows it |
| Sleep displays (screen off) | Power | MISSING | GNOME offers no call for it that programs may use |
| Show screen saver | Power | MISSING | GNOME has no screen saver; lock covers it |
| Play/pause, next, previous | Media | HAVE | "Now playing" (MPRIS) |
| Mute, volume up/down | Audio | HAVE | |
| Set volume to value / presets 0-100% | Audio | HAVE (SYS-030) | |
| Per-app volume mixer | Windows | HAVE (SYS-060) | "Volume of apps" |
| Sound output/input device switch | Windows | HAVE | "Sound devices" (SYS-011) |
| Microphone mute | Windows | HAVE | "Mute or unmute the microphone" |
| Camera mute | Windows | HAVE (SYS-031) | GNOME's privacy switch: apps using the camera portal are refused |
| Show desktop | Display | HAVE (SYS-037) | Minimises all windows on the workspace |
| Toggle light/dark | Appearance | HAVE | "Dark appearance" |
| Auto dark mode on a schedule | Windows | HAVE (SYS-061, SYS-113) | By the clock or with the sun |
| Night light toggle | Windows | HAVE | "Turn on Night light", "Turn off Night light" |
| Open trash, empty trash with warning | Files | HAVE | "Open the trash", "Empty the trash" (asks first) |
| Eject all disks | macOS | HAVE (SYS-034) | "Eject drives": one or all |
| Toggle hidden files in file manager | Files | HAVE (SYS-035) | GTK 4 file chooser key that Files uses |
| Quit all apps (with exclusions) / except frontmost | Apps | HAVE (SYS-039) | No exclusion list |
| Hide all apps except frontmost | Apps | HAVE (WRK-044) | "Hide all other windows" |
| Restart frontmost app | Apps | HAVE (WRK-059) | Asks first |
| Dismiss notifications | macOS | HAVE (SYS-038) | |
| Wi-Fi list and toggle, Bluetooth list and toggle | Connectivity | HAVE | |
| Airplane mode | Windows | HAVE (SYS-032) | GNOME's rfkill service |
| Power mode | Not in Raycast | HAVE (extra) | power-profiles-daemon |

### 30. Script commands

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Run scripts with metadata header | Script commands | HAVE | CMD-017, AUT-012; reads `@raycast.` headers too (`site/build/script-reference.md`) |
| Title, description, icon (emoji), package name | Metadata | HAVE | |
| Modes: silent, compact, fullOutput, inline (refresh) | Output modes | HAVE (CMD-147) | Inline ones run again only while the palette is open, at most every 10 seconds |
| Up to 3 arguments, text/password/dropdown | Arguments | HAVE (CMD-101, CMD-133) | A secret one is shown as dots and not remembered |
| needsConfirmation | Ask first | HAVE | |
| currentDirectoryPath | Working dir | HAVE | CMD-101 |
| Create Script Command from a template | Scaffold | HAVE | CMD-100, "New script", Shell or Python |
| Add script directories (several) | Settings | HAVE | CMD-101, `TerminalSettings.qml` |
| Hotkey and alias per script | Configure | HAVE | |
| Script as fallback command | Fallback | HAVE | CMD-102 |
| Icons as files or URLs | Icon | PARTIAL | CMD-101: picture files; addresses are not loaded (rule 5) |

### 31. Themes

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Built-in theme collection | Curated | HAVE | CMD-084, seven of our own |
| Theme Studio: background colour/gradient, text, support colours | Editor | HAVE (CMD-085, CMD-148) | Every colour, with contrast warnings, and a gradient for the palette from one colour to another |
| Separate themes for light and dark | Setting | HAVE | CMD-084 |
| Switch Theme command | Command | HAVE | CMD-084 |
| Share/import themes as URL or JSON | Sharing | HAVE | CMD-086, as JSON or a file |
| Community theme gallery | themes.ray.so | PARTIAL (CMD-153) | A gallery of ready themes made for Daylayer. None from others. Not tested by hand |

### 32. Auto Quit

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Quit apps after N minutes in background | Per app, 1-15 min | HAVE (SYS-058) | 1 to 240 min; a close request, never a kill |
| Skip while recording or media playing, or app frontmost | Rules | HAVE (SYS-058) | Also with a dialog open or an unsaved mark in the title |
| Enable/disable from app action panel | Action | HAVE (SYS-058) | |

### 33. Run (Windows)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Replace Windows Run dialog | Windows | N/A | Linux closest: `> command` (CMD-006) and GNOME's Alt+F2 |
| Run history | History | HAVE (CMD-122) | `>` lists the last 20 commands, until Daylayer ends; they are not saved, as they may hold secrets |
| Custom run commands with alias | Aliases | PARTIAL | Scripts with aliases cover it |

### 34. Games (Windows)

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Discover games from launchers | Steam, Epic, GOG... | HAVE (SYS-064, SYS-072) | Steam, Lutris (needs the `sqlite3` program), Heroic, Bottles and apps of the Game category. The launchers' files were read as their source describes them; not tested with the real programs |
| Game mode pauses hotkeys | Foreground detection | HAVE (SYS-062) | While any app fills the screen; needs the companion |
| Auto HDR | Windows | N/A | |

### 35. Wrapped

| Feature | Raycast | Daylayer | Evidence / notes |
|---|---|---|---|
| Year in review (most used apps, commands) | Local, encrypted | HAVE (SYS-063) | Local, off at first, not encrypted: a file only the user can read |
| Copy slide as image | Sharing | HAVE (CMD-152, NOT-080) | A line of My year, or a part of a note. Not tested by hand |

## Raycast AI vs Daylayer: feature gaps

Source: Raycast manual (`raycast-manual-full.md`, AI section lines 5328 to 8353, iOS 8353 to 9070, Account/Teams/Enterprise 9070 to 11345, Raycast Agents 11834 to the end). Daylayer state read on 2026-12-22 from `app/launcher/launcher_tools.cpp` (`assistant()`, `askAssistant()`, `askAboutRows()`), `app/qml/settings/AiSettings.qml`, `app/qml/settings/ExtensionCatalog.qml` ("ai"), `site/palette/ai.md`, `doc/modules/ai.md`, `doc/09-progress.md`, `doc/18-launcher-research.md`, `doc/10-security-governance.md`.

### What Daylayer has today (baseline)

Updated on 2026-12-22 with AI-040 to AI-055 ([module](modules/ai.md), [ADR 0017](adr/0017-ai-providers.md)). None of it is tested by hand yet.

- `ask <question>` in the palette, and an **Ask** row under any search. The answer streams in as Markdown and takes follow-ups; Ctrl+J goes on in the chat window.
- A chat window with saved chats, a model and a preset per chat.
- Answers from Ollama, any OpenAI-compatible server or service, or Claude Code without tools.
- AI commands: 21 built in, and the user's own, each a palette command. **Ctrl+T** on selected text lists those that work on it.
- Every row and chat says where the text goes. Nothing is sent before Enter.
- Codex is left out on purpose: it can run commands of its own, and no way was found to show that it cannot.

Legend for "Without subscription?": **Local** = works with Ollama or another local server, **CLI** = the user's own Claude Code / Codex login, **Key** = the user's own API key. "n/a" when the row needs no model.

### 1. Quick AI (ask from the root search)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Ask from root search with Tab | Type a question, press Tab, it is submitted to Quick AI in the same window | HAVE | Local, CLI | AI-047 |
| Tab with empty search opens empty Quick AI | Fresh prompt | HAVE (AI-172) | Local, CLI | Goes on with the last chat for 5 minutes, by a setting |
| Quick AI as fallback command | Unmatched text + Enter goes to Quick AI | HAVE | Local, CLI | The Ask row under any search |
| Quick AI command with empty prompt | Run "Quick AI" from root search | HAVE | Local, CLI | The `ask` page |
| Answer in the same window | Answer replaces the list in the launcher | HAVE | Local, CLI | Shown in the palette preview |
| Streaming answer | Tokens appear as they arrive | HAVE | Local, CLI | AI-040 to AI-042 |
| Markdown rendering of answers | Headings, lists, tables rendered | HAVE | n/a | No HTML, pictures as text |
| Code blocks with language, copy button, line wrap toggle | Per-block copy, wrap toggle | HAVE (AI-179) | n/a | One switch on every code block |
| Enter pastes into the previous app | Primary action paste; can switch to copy | HAVE (AI-170) | Local, CLI | Copies at first; a setting makes it type (companion) or go on in the chat |
| Primary action setting (paste / copy) | Settings > Quick AI > Primary Action | HAVE (AI-170) | n/a | Copy, type in or chat; an AI command has its own |
| Follow-ups (it is a conversation) | Keep typing after an answer | HAVE | Local, CLI | AI-047; the messages are sent again each time |
| Regenerate (Ctrl+R) | Same model again | HAVE | Local, CLI | |
| Regenerate with another model (Ctrl+Shift+R) | Pick model, rerun | HAVE (AI-171) | Local, CLI | Ctrl+Shift+R in the palette; in the chat window choose a model, then Ctrl+R |
| New conversation (Ctrl+N) | Fresh Quick AI chat | HAVE | Local, CLI | |
| Navigate recent Quick AI chats (Ctrl+[ / ]) | Step through history | HAVE (AI-171) | Local, CLI | Among all kept chats |
| Dictate a message (Ctrl+M) | Mic into composer | HAVE (AI-166) | Local | With the dictation of AI-007 |
| Attach context via `@` / Add Context menu | Focused window, selected text, area, screen | HAVE (AI-080, AI-082) | Local (vision model), CLI | Ctrl+U, or the "Ask AI about" commands; no `@` |
| Collapsed long messages (Show more) | Messages over 10 lines fold | HAVE | n/a | Over 8 lines |
| Ask User Question (multiple-choice card) | Model pauses and offers options | MISSING | Local (tool-capable model), CLI | Needs tool calling. Low priority |
| Auto model with Lightweight/Balanced/Flagship | Raycast routes between its own models | N/A | | Routing between Raycast's paid models. A local "fast / smart model" pair setting is the closest idea |
| Change model mid-conversation | Action Panel > Change Model | HAVE (AI-048, AI-171) | Local, CLI | Ctrl+Shift+M in the palette |
| Default model per surface (Quick AI, Chat, Commands) | Three defaults, plus reasoning effort | HAVE (AI-094) | Local, CLI | Effort is per chat |
| Reasoning effort dropdown | Per model that supports it | HAVE (AI-090) | CLI, Key | Per chat in the window: Ollama `think`, `reasoning_effort`, Claude `--effort` |
| Manage Models (enable/disable, details, sort, group) | Model list with speed, intelligence, context | HAVE (AI-092) | Local, CLI, Key | Size, context, abilities, search and a switch; no sorting |
| Continue in AI Chat (Ctrl+J) | Move the conversation with history and attachments | HAVE | Local, CLI | AI-047 |
| Auto-new chat after inactivity | 5 min to never | HAVE (AI-160) | n/a | Always, 5 minutes to 1 day, or never |
| Hide Tab hint setting | Cosmetic | HAVE (AI-172) | n/a |  |
| Conversation history combined or separate | Quick AI + Chat history views | MISSING | n/a | |
| Where-it-goes label on every row | (Raycast: not per row) | HAVE | | Daylayer is ahead here: "Stays on this computer" / "Sends it to Anthropic" |

### 2. AI Chat (chat window)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Separate chat window | Own window, beside your work | HAVE | Local, CLI | AI-045 |
| Composer: Enter sends, Shift+Enter newline; send key setting | Enter or Ctrl+Enter | HAVE (AI-088) | n/a | Enter or Ctrl+Enter |
| Persistent chat history | Sidebar with every chat | HAVE | Local, CLI | AI-046; can be turned off |
| Edit a previous message and rerun | Pencil icon, or Up in empty composer | HAVE | Local, CLI | Pen under the message; no Up key |
| Regenerate, new chat | Ctrl+R, Ctrl+N | HAVE | Local, CLI | |
| Zoom (Ctrl +/-/0) | Chat window zoom | HAVE (AI-088) | n/a | The text of the messages |
| Dictate into composer | Mic button, Ctrl+M | HAVE (AI-166) | Local |  |
| Steer or queue follow-ups while streaming | Queue (default) or steer into the current run | HAVE (AI-087, AI-162) | Local, CLI | Queue, or Ctrl+Shift+Enter: the answer stops, what came stays, and the new words go. No model takes words while it writes |
| Collapsed long messages | Show more / Collapse | HAVE | n/a | |
| Find in chat (Ctrl+F) | Highlight matches | HAVE (AI-086) | n/a | Marks the message, not the word |
| Ask User Question | Multiple-choice card | MISSING | Local (tools), CLI | |
| Model picker in title bar and `/` menu | Search models, image-capable, reasoning | HAVE (AI-048, AI-173) | Local, CLI, Key | Under the message box, with search, and `/` |
| Creativity (temperature) | None to Maximum | HAVE (AI-091) | Local, Key | Not for Claude Code, which has no option for it |
| Web search toggle | Model pulls live results | PARTIAL | CLI (provider search), Key | AI-136: a tool with a key for Brave, Tavily or a SearXNG address; each search asks. Built, not tried by hand |
| Memory across chats | Remembers durable facts | HAVE (AI-054, AI-095) | Local, CLI | What the user adds, and what a model finds once that is turned on |
| Long conversations auto-summarised | "Summarizing chat..." when the context fills | HAVE (AI-089) | Local, CLI | The summary shows at the top of the chat |
| Oversized attachments saved to a file, model gets head + path | Automatic | PARTIAL (AI-165) | CLI | Cut, and the card and the model are told; not saved for tools to read |
| Attach files (docs, code, images) | `@` or attach button | HAVE (AI-080, AI-163, AI-164) | Local (vision model for images), CLI | PDF with `pdftotext`, office files with `unzip`, if installed |
| Attach notes | Raycast Notes | HAVE (AI-080) | Local, CLI | |
| Attach clipboard history item | Pick a clip | HAVE (AI-080) | Local, CLI | |
| Attach browser tab | Needs browser extension | HAVE (AI-220) | Local, CLI | "+", The page in the browser: the tab in front. Another tab: **Open tabs**, then **Ask AI about the page**. Not tested in a browser |
| Attach focused window / selected text / window / area / screen | Screen Awareness captures | HAVE (AI-082) | Local (vision), CLI | The window in front needs the companion; no picking of any window |
| Attach calendar events (Mac) | Today and upcoming | HAVE (AI-080) | Local, CLI | Coming ones, without the link of the call |
| Send to AI commands push into active chat | Reuse chat within inactivity window | HAVE (AI-174) | Local, CLI | The "Ask AI about ..." commands |
| Tool use (web search, image gen, terminal, AI Extensions, MCP) | Per-chat tool toggles | PARTIAL | Local (tool models), CLI | AI-110 to AI-137: own tools, MCP servers and web search. AI-192: a switch per chat for each group and server; built 2026-12-22, not tried by hand. No pictures, no terminal |
| Tool permissions: Ask / Auto / Always Allow, per chat | Approval cards, allow list | PARTIAL | Local, CLI | AI-113, AI-114: a card, and "always" for changes only. Not per chat, and no Auto on purpose ([ADR 0026](adr/0026-ai-tools-and-permissions.md)) |
| Drag generated images out | Drag and drop | N/A | | Image generation runs on Raycast servers |
| Presets in chat (Change Preset) | Instructions + model + tools | PARTIAL | Local, CLI | Instructions, model, icon; no tools (AI-049, AI-097) |
| Skills, Projects, Automations in chat | See their sections | PARTIAL | | AI-133 to AI-135; see their sections |
| Pin, rename, archive, delete chats | Sidebar actions | HAVE (AI-046, AI-086) | n/a | |
| Mark as unread | Sidebar | HAVE (AI-086, AI-169) | n/a | Ctrl+Shift+D |
| Recently Deleted (60 days), restore | Soft delete | HAVE (AI-086) | n/a | 30 days |
| Delete all chats | Keeps pinned | PARTIAL | n/a | Pinned ones too, after a second press |
| Copy chat as text | Whole conversation | HAVE | n/a | |
| Branch chat | Continue in a new chat with history so far | HAVE (AI-086) | Local, CLI | Under each answer |
| Move chat to project (drag) | Drag onto project | HAVE (AI-167) | n/a |  |
| Search chat titles and content | Sidebar search | HAVE | n/a | |
| Ctrl+1..9 jump to chat | Hold Ctrl to see numbers | HAVE (AI-086) | n/a | No numbers shown |
| Auto-archive after inactivity | Setting | HAVE (AI-161) | n/a | When the chat window opens; never at first |
| Always on top | Keep chat above other windows | HAVE (AI-088) | n/a | Through the companion (`chat-above`) after a logout; X11 without it |
| Background notifications when a reply finishes | Done / needs confirmation / failed | HAVE (AI-088) | Local, CLI | |
| Prevent sleep during AI runs | Setting | HAVE (AI-088) | Local, CLI | Always, no setting |
| Chat history sync across devices | Cloud Sync | N/A | | No Daylayer cloud, no account (decided) |
| Error states: out of credits, rate limit, context too long | Messages with retry | HAVE | | And what is wrong with a provider before it is asked (AI-096); a long chat is summarised |

### 3. Dictation

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Speech to text anywhere, pasted into the focused app | Hotkey, speak, text pasted | HAVE (AI-007, AI-026) | Local | Whisper, if installed. Typed through the companion ([ADR 0022](adr/0022-local-reading-and-dictation.md)), else shown in the palette; tested with stand-ins, not with the real programs |
| Setup screen (mic permission, hotkey, practice field) | One-screen onboarding | HAVE (AI-154) | n/a | The settings page says what is missing and has a field to practise in |
| Toggle hotkey and hold-to-talk | Press again to accept, or hold | PARTIAL | Local | Press again to finish. No hold-to-talk: it needs to see key releases (rule 2, ADR 0022) |
| Single modifier / double-tap hotkeys | Right Cmd, fn | N/A | n/a | Needs a key hook (rule 2, ADR 0022) |
| Dictation pill (waveform, timer) | Small floating pill | HAVE | n/a | Rendered offscreen; not tested by hand |
| 20 minute session limit | Auto-stop | HAVE | n/a | The last minute counts down |
| Cleanup of fillers, punctuation, grammar | Automatic | HAVE (AI-026, AI-150) | Local, CLI | Fillers, spaces and capitals by local rules; grammar by rewriting with AI |
| Default rewriting None / Light / Strong | Setting | HAVE (AI-150) | Local, CLI | None at first. The settings say where the text goes. Not tested with a real model |
| Custom instructions for dictation | Global guidance | HAVE (AI-150) | Local, CLI | They go along with every rewriting |
| App context (frontmost app, field, nearby text) | Improves accuracy | PARTIAL (AI-151) | Local, CLI | Only which app is in front, on this computer, to choose its style. The text around the cursor is not read (ADR 0015) |
| Vocabulary (50 words) | Passed to the model | HAVE | Local | Given to Whisper, and the spelling is put right afterwards |
| Add word to vocabulary command | Selected word or argument | HAVE (AI-155) | n/a | "Add a word to dictation" |
| Styles (Email, Messaging, custom) per app/site | Auto styling by app | HAVE (AI-151) | Local, CLI | A line per app, such as "Slack: short and friendly". Needs the companion. Not per site |
| Dictate to note | Save to Notes | HAVE | Local | "Dictate a note" adds to the notes file |
| Dictate to AI (opens Quick AI / Chat, with focused window) | Voice prompt | HAVE (AI-156) | Local | "Dictate a question to ..." asks in the palette. Without the focused window |
| Dictation history (paste, copy, delete, regenerate) | Local history | PARTIAL | Local | Off at first; copy and delete, 200 texts. The sound is never kept, so no regenerate |
| Get last transcription | Command | HAVE | n/a | "Past dictations"; the last one is kept in memory without a history |
| Statistics (WPM, time saved, words) | On-device | HAVE (AI-153) | n/a | Words, minutes and words a minute, only while the history is on |
| Microphone priority list, system default | Reorder, exclude | HAVE (AI-202) | n/a | The first one in the list that is there. built 2026-12-22, not tried by hand |
| Keep microphone warm | Experimental | MISSING | n/a | Not worth it early |
| Language auto or fixed | Setting | HAVE | Local |  |
| Output action paste / copy / both | Setting | PARTIAL | n/a | Type, or show in the palette to copy. GNOME lets no program in the background set the clipboard |
| Finish/cancel keys | Enter/Esc or Ctrl+Enter/Ctrl+Esc | PARTIAL | n/a | The same keys finish; cancel is on the pill and in the palette. The pill never takes the keyboard |
| Context-aware paste (leading space, capitalisation) | Experimental | N/A | n/a | The companion tells only where the cursor is, never the text before it (ADR 0015) |
| Auto submit (always / keyword) | Presses Enter after paste | N/A | n/a | A line break typed for the user would send a message; synthetic keys are not allowed (rule 2) |
| Sound effects, pause/lower/mute media while recording | Settings | HAVE (AI-152, AI-200, AI-201) | n/a | Pauses players over MPRIS, or turns other sound down to a fifth; soft sounds at both ends. All off at first. Sounds and lowering: built 2026-12-22, not tried by hand |
| Migrate from other dictation apps | Wispr Flow, Superwhisper... | N/A | | Mac/Windows apps. Linux equivalents (nerd-dictation, Speech Note) could be imported later |
| Cloud transcription (ElevenLabs ZDR) | Server-side | N/A | | Daylayer goes local (whisper.cpp). Optional own-key STT could come later |
| 2,000 free words, then Pro | Paywall | N/A | | No paywall |
| `@dictation` AI extension | Ask about history | HAVE (AI-195) | Local | Only while the history is on. built 2026-12-22, not tried by hand |

### 4. Screen Awareness

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Send Focused Window to AI (hotkey, double-tap right Ctrl) | Capture app, title, text, selection, screenshot | PARTIAL (AI-082) | Local (vision model), CLI | A picture through the portal, cut to the window; keys of the user's choice, no double tap |
| Capture pieces: app name + title | From the OS | PARTIAL | | The app's name |
| App content via accessibility | Readable text | MISSING | Local, CLI | Left out: apps publish it only while accessibility is on for the whole session ([ADR 0025](adr/0025-attachments-screen-and-memory.md)) |
| Selection (passive, no clipboard) | From accessibility | HAVE (AI-080) | Local, CLI | The PRIMARY selection |
| Focused control and its value | Field contents | MISSING | Local, CLI | Left out, as above |
| Screenshot of the window | Image attached | HAVE (AI-082) | Local (vision), CLI | For models that cannot see, the text in it (AI-083) |
| Browser page title, URL, content | Needs browser extension | PARTIAL (AI-223) | | For dictation only the address chooses a style; the page's content is not used |
| Selected files in the file manager | Finder only | MISSING | Local, CLI | Nautilus exposes selection only through its own extension API; skip |
| Never captures its own windows | Excluded | HAVE (AI-082) | n/a | They are hidden first |
| Attachment card showing what was captured | Capture type, included sources | HAVE (AI-081) | n/a | |
| Send Selected Text to AI | Selection only | HAVE (AI-084) | Local, CLI | And Ctrl+T for the AI commands |
| Send Screen / Screen Area to AI | Screenshot | HAVE (AI-082, AI-084) | Local (vision), CLI | |
| Send Element to AI | Pick a UI element under the pointer | MISSING | | AT-SPI hit test; low priority |
| Send Window to AI (pick any window) | Screenshot + outline | MISSING | Local (vision), CLI | Portal window pick, or companion |
| `@screen-awareness` AI extension (model decides to look) | Tool | MISSING | Local (tools), CLI | |
| Primary action: Chat or Quick AI | Setting | HAVE (AI-172) | n/a | What Tab opens |
| Capture only on request, nothing stored | Privacy | HAVE (principle) | | Matches Daylayer rules; keep it |

### 5. AI Commands and Quick Fix

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Built-in commands (improve writing, fix spelling, explain, tone professional/friendly, find bugs, summarise webpage, ask about webpage) | Ship ready | PARTIAL | Local, CLI | 21 (AI-097); none for web pages |
| Quick Fix (fix text in place with one hotkey) | Replace selection or whole field | HAVE (AI-085) | Local, CLI | The selected text only, with the user's model; typed back after Enter |
| Prefer selection vs whole field | Setting | MISSING | n/a | |
| Preserve formatting (Slack, Notion) | Experimental | N/A | | Rich text through input method is not possible |
| Create AI Command form | Prompt, name, icon, model, creativity, reasoning, output, highlight changes, tags | HAVE (AI-051, AI-097, AI-176) | Local, CLI | Marked changes only for Quick Fix (AI-085) |
| Placeholders `{selection}`, `{clipboard}`, `{argument name=...}`, date, focused app | Dynamic placeholders | HAVE | Local, CLI | Those of snippets; no focused app |
| `@extension` inside a command prompt | Tool use in a command | MISSING | Local (tools), CLI | |
| Output: open in window, or replace selection | Two behaviours | PARTIAL | | Shown, copied, or typed after Enter (AI-052) |
| Highlight editing changes (diff) | Shows what changed | PARTIAL (AI-085) | n/a | For Fix spelling and grammar and Quick Fix |
| Continue the result in chat | From the result window | HAVE | Local, CLI | Ctrl+J |
| Default model for AI Commands | One place to change | HAVE (AI-094) | Local, CLI | |
| Search AI Commands; edit, duplicate (Ctrl+D), delete | Manage list | HAVE | n/a | Settings and palette (AI-051) |
| Duplicate a built-in to customise | Built-ins read-only | HAVE | n/a | |
| Tags and filter | Organise | HAVE (AI-097, AI-178) | n/a | In Settings, and by the search |
| Share command link | raycast.com link | N/A | | Needs Raycast's server; a JSON export covers it |
| Import AI commands from JSON | File import | HAVE | n/a | AI-053; models are left out |
| Each command as its own root-search item with alias/hotkey | Like any command | HAVE | | AI-050 |

### 6. AI Extensions (tools)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| `@`-mention an extension; model picks tools | Chat, Quick AI, root search | HAVE | Local (tool models: qwen, llama3.x), CLI | AI-117. In the palette it opens the chat window, where the card can be seen. Not with Claude Code. Built, not tried by hand |
| Chain several extensions in one prompt | Multiple @ | HAVE | | AI-117: several "@", and up to 20 calls in an answer. Built, not tried by hand |
| Built-in tools: calculator, clipboard, files, notes, snippets, quicklinks, calendar, settings, applications, focus, weather, location, terminal, selected text, screen awareness, manual, memory | ~25 built-in | PARTIAL | Local, CLI | AI-118 to AI-127. Not there: apps, focus, weather, location, terminal, selected text, screen, memory. Built, not tried by hand |
| `@manual` (ask the manual) | Answers from docs | HAVE | Local, CLI | AI-127: `site/` is built in and searched by words. Built, not tried by hand |
| `@terminal` runs shell commands | Runs and reasons about commands | N/A | | Left out on purpose: no command from a model runs ([ADR 0026](adr/0026-ai-tools-and-permissions.md)) |
| Store with AI-extension category | Filter by tools | PARTIAL (AUT-038) | | The store page is built and closed until its repository and key exist; no AI category |
| Permissions: Ask / Auto / Always Allow | Global + per chat | PARTIAL | | AI-113, AI-114: Daylayer's reading tools run without asking, the rest asks. No Auto |
| Approval card: Allow / Always allow / Deny, show exact command | Keyboard: Enter, Ctrl+Enter, Esc | PARTIAL | | AI-113: by mouse, or Tab and Space. No Enter for yes, so that a key meant for the chat allows nothing. Built, not tried by hand |
| Auto-review rules, global allow list | Settings > Tools | MISSING | | |
| Custom instructions per extension | Free text | MISSING | | |

### 7. Automations (scheduled prompts)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Schedule a prompt: once, hourly, daily (days), custom cron | Runs while the app runs | HAVE | Local, CLI | AI-135: once, every few hours, or on days at a time. AI-196: cron with five fields, with the next three times. built 2026-12-22, not tried by hand |
| Result into a new chat or an existing chat | "Automated by" label | HAVE | | AI-135: a new chat with the name and date. AI-197: or one that the user chose, with its model, without a label. built 2026-12-22, not tried by hand |
| Create with AI / `@automations` | Model drafts it, user confirms | MISSING | Local, CLI | Later |
| Example library | Ready-made starters | HAVE (AI-203) | n/a | Six of our own. built 2026-12-22, not tried by hand |
| Missed runs fold into one run at next launch | Catch-up | HAVE | n/a | AI-135. Built, not tried by hand |
| Busy chat: wait until idle | Queue | HAVE (AI-197) | n/a | built 2026-12-22, not tried by hand |
| Run now, enable/disable, delete | Manage list | HAVE | n/a | AI-135. Built, not tried by hand |
| Notifications on finish / needs approval | Background notifications | HAVE | | AI-135: without any text of the answer. Built, not tried by hand |
| Rule: AI only runs when the user starts it, automations are the opt-in exception | Privacy doc | HAVE | | [ADR 0027](adr/0027-automations-and-daylayer-as-server.md): the schedule is the user's request, and it does not run if the text would go elsewhere than agreed |

### 8. Presets

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Preset = name, icon, model (or inherit), instructions, allowed tools, reasoning | Saved setup | PARTIAL | Local, CLI | Name, icon, tags, instructions, model (AI-049, AI-097) |
| Built-in "Deep Research" preset | Ships | N/A | | Depends on web search; skip |
| Switch preset in chat (Action Panel, `/` menu) | Change Preset | HAVE | | Under the message box |
| New chat with preset; preset as root-search item with alias/hotkey | Launch directly | HAVE | | Reuses Daylayer alias/key system |
| Model locked by preset | Picker locked | HAVE (AI-175) |  |  |
| Import presets JSON; Preset Explorer | ray.so library | HAVE (AI-053, AI-177) |  | JSON import, and 14 presets of our own |

### 9. MCP (Model Context Protocol)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Install MCP server (stdio or HTTP), form with command, args, env, URL, headers | Install form | HAVE | Local (tool models), CLI | AI-128, AI-129: one header per server. Not for Claude Code. Built, not tried by hand |
| Import `mcpServers` JSON (Claude Desktop, Cursor) | Bulk import | HAVE | | AI-130: from a file or pasted, with a review; values go to the keyring. Built, not tried by hand |
| OAuth (dynamic / static) for HTTP servers | Full flow | HAVE (AI-190) | | In the user's browser, as MCP's specification of 2025-06-18 says ([ADR 0030](adr/0030-mcp-sign-in-and-more-tools.md)). built 2026-12-22, not tried by hand |
| Manage servers: status Running/Stopped/Error, tool list, logs, start/stop/restart | Command | HAVE | | AI-131. Built, not tried by hand |
| `@server` mention; "Ask <server>" root item | Scoped question | HAVE | | AI-117, AI-198. built 2026-12-22, not tried by hand |
| Custom instructions per server | Free text | HAVE (AI-191) | | built 2026-12-22, not tried by hand |
| MCP tool permissions | Same as extensions | HAVE | | AI-113: off at first, each call asks; "always" only for local ones that say they only read |
| Extensions that bundle an MCP server | Auto-install | N/A for now | | Depends on the store (ADR 0010) |
| Raycast as an MCP server for Claude Code, Codex, Cursor (localhost, token per app) | Shares notes, snippets, clipboard, commands | PARTIAL | CLI | AI-132: `daylayer mcp`, reading tools only. Its socket is there only while this is on. Built, not tried by hand |
| Shared extensions switches, resources (snippets, quicklinks, notes), connected apps with revocable tokens | Settings | PARTIAL | | AI-132: a switch per tool; any program of the user's can ask. No token per program: one program of the user can read another's, so it would protect nothing ([ADR 0030](adr/0030-mcp-sign-in-and-more-tools.md)) |

### 10. Skills

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| `SKILL.md` folders auto-discovered (`~/.claude/skills`, `~/.agents/skills`, ...) | Catalog of name + description, loaded by tool call | PARTIAL | Local (tools), CLI | AI-133: from folders the user adds, none found by itself; not with Claude Code. Built, not tried by hand |
| Discover automatically toggle per chat | Setting | MISSING | | |
| `@`-mention a skill | Forces it | HAVE | | AI-133. Built, not tried by hand |
| Settings list of skills, extra folders, live reload | Watch folders | PARTIAL | | AI-133: list and folders, read again each time; a switch per skill |
| Skills not used in AI Commands | Rule | n/a | | |

### 11. Projects

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Group chats under a project with instructions | Sidebar section | HAVE | Local, CLI | AI-134: with text files too. Built, not tried by hand |
| Project memory (summary every few hours) | Per project | HAVE (AI-168) | Local, CLI | Off at first; by itself once a day with a local model only, else on a button |
| Working directory, follows `AGENTS.md` | Default place for file/terminal work | MISSING | CLI | Only meaningful with tools; Claude CLI does this natively when run in that folder (Daylayer runs it in an empty folder on purpose) |
| Project as a root-search item, deeplink | Opens in chat | HAVE (AI-167) |  | Starts a chat in it |
| Move, remove, delete keeps chats | Sidebar | HAVE | | AI-134. Built, not tried by hand |

### 12. Personalization

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Profile (text about you) sent with every chat | Manual | HAVE | Local, CLI | AI-054; shown in Settings, empty by default |
| Memory built from chats every few hours | Automatic summary | HAVE (AI-095) | Local, CLI | Once a day with a model on this computer; with others on a press |
| View, generate, regenerate, reset memory | Settings dialog | HAVE (AI-095) | | In Settings |
| Add to Memory (selected text), "remember this" | In chat | PARTIAL | | Star under a message, or in Settings (AI-054) |
| Import from Claude Code / Codex (Agents) | Reads their notes | MISSING | CLI | Idea: read `~/.claude/CLAUDE.md` with consent |

### 13. AI Credits and usage

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Monthly credits, top-ups, plans | Billing | N/A | | Daylayer sells no AI (decided) |
| Cost meter in model picker | Credits per model | N/A | | Could show "local / your account / your key" instead (Daylayer already labels where text goes) |
| `/usage`, per-response credits, low-credits pill | Usage panel | N/A | | |
| Subscription usage windows (5-hour, weekly) for Claude/ChatGPT | Shown in `/usage`, menu bar | MISSING | CLI | Looked at on 2026-12-22: Claude Code has no documented way to read them without a question to the model |
| Usage in the menu bar | Mac only | MISSING | | A GNOME top-bar item would need the companion; low priority |
| Token usage per model (Agents) | Local chart | MISSING | | Optional |

### 14. Local models (Ollama)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Use Ollama models in Quick AI, Chat, Commands | Model picker "Local" section | HAVE | Local | AI-040; not tested with a real Ollama |
| Install a model by name from settings, link to library | `qwen3.8:latest` + Install | HAVE | Local | AI-055; not tested with a real Ollama |
| Detect models pulled by hand, Sync Models | Status line | HAVE | Local | Asked when the settings or the chat open |
| Start the Ollama server on demand | Raycast starts it | HAVE (AI-093) | Local | A child process that ends with Daylayer |
| Capabilities from Ollama (vision, tools, thinking) | Read per model | HAVE (AI-092) | Local | |
| Delete / disable a local model | Manage Models | HAVE (AI-092, AI-093) | Local | |
| Remote Ollama host | Ollama Host field | PARTIAL | Local (LAN) | Through its OpenAI-compatible address, with https only |
| Context cap 64k for local | Reliability | HAVE | Local | As much as the chat needs, from 8192 to 65,536 tokens |
| Install Ollama button | Opens download | PARTIAL | | Settings names the site; no link |
| LM Studio / llama.cpp server / other OpenAI-compatible local servers | Via Custom Providers | HAVE | Local | AI-041; not tested with the real ones |
| Model manager for Daylayer's own models (whisper, OCR, embeddings) | (Raycast has none) | PLANNED (AI-017, AI-018) | Local | Signed manifests, sizes, CPU fallback, per AI module |

### 15. Extension models

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Store extensions provide models (Groq, Cerebras, Vercel, Ollama) | Join the picker after "Allow" | N/A for now | | Needs Daylayer's own extension protocol (ADR 0005) and store (ADR 0010). Worth a slot in that protocol later |

### 16. Custom providers (OpenAI-compatible)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| `providers.yaml` with `base_url`, models, abilities | File watched, no restart | HAVE | Local, Key | AI-041, in Settings instead of a file |
| API key in settings, encrypted, never in the file | Keychain | HAVE | Key | AI-043, Secret Service over D-Bus, no dependency |
| Abilities: temperature, vision, system message, tools, reasoning | Flags | PARTIAL (AI-092) | | Read from the server where it says so; vision can be set by hand |
| Tools block (web search via Tavily, Exa, Brave, Jina...) | Opt-in, own keys | MISSING | Key | Later |
| Invalid config badge with the parse error | Settings | HAVE (AI-096) | | Under the provider |
| Examples: LiteLLM, Bedrock, LM Studio, local agents (OpenClaw, Hermes) | Docs | MISSING | | Daylayer docs could ship the same examples |
| `include_user_email` header | Raycast account email | N/A | | No account |

### 17. Bring Your Own Key

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Keys for Anthropic, Google, OpenAI, OpenRouter | One per provider, verify button | HAVE | Key | AI-041, AI-043; not tested with a real key |
| Verify key, link to provider console, enable/disable, delete | Settings rows | PARTIAL | Key | Test sends one short question (AI-055); a button opens the key page (AI-180). No switch to turn one off |
| Key icon next to models using your key | Picker marker | PARTIAL | | "Goes to ..." instead |

### 18. Bring Your Own Subscription (Claude Code / Codex)

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| Claude subscription through Claude Code | Sign in with `claude /login`, models in picker | HAVE | CLI | AI-042: streamed, model choice, chat, no tools |
| ChatGPT subscription through Codex CLI | `codex login` | MISSING | CLI | Looked at again on 2026-12-22: its read-only sandbox still reads files and runs commands (ADR 0017) |
| Account status row (connected, plan, signed out, not installed), refresh | Settings | PARTIAL | CLI | Installed or not, and a Test button |
| Finds CLIs in PATH, `~/.local/bin`, npm global | Discovery | HAVE (AI-199) | CLI | Also `~/.npm-global/bin` and the folder in `~/.npmrc`; not nvm. built 2026-12-22, not tried by hand |
| Attachments, reasoning effort, prompt suggestions | Carried over | PARTIAL | CLI | Attachments and effort (AI-080, AI-090); no suggestions |
| Tools (AI Extensions, MCP, Skills) with the app as tool host | Raycast hosts tools | MISSING | CLI | Claude Code stays without tools: no way was found to show that only Daylayer's own server is reachable. The other way round is written: `daylayer mcp` in the user's own Claude Code (AI-132) |
| Web search through the provider | Provider's search | MISSING | CLI | As above: Claude Code stays without tools |
| Usage limits (5-hour, weekly) | `/usage`, Show Claude Usage | MISSING | CLI | See Credits |
| Pause all subscriptions toggle | Settings | PARTIAL | | "Off" in AI answers |
| Version compatibility message | Too old / too new | MISSING | CLI | Useful: pin a minimum CLI version and say so |
| Gemini CLI (free tier with a Google login) | Not in Raycast | MISSING | CLI | Idea beyond Raycast: a third "own login" option with a free tier (check its non-interactive and no-tools flags) |

### 19. Privacy and security

| Feature | Raycast behaviour | Daylayer status | Without subscription? | Notes |
|---|---|---|---|---|
| AI runs only when the user triggers it | Principle | HAVE | | Daylayer: nothing sent before Enter |
| Prompts not logged | Principle | HAVE (rule 4) | | Chats in 0600 files, saving can be turned off |
| Model providers ZDR, no training | Contracts | N/A | | Provider terms apply to the user's own account; say so per row (Daylayer already names the company) |
| Bring-your-own requests bypass vendor servers | Except Anthropic/Google/OpenAI BYOK | HAVE (by design) | | Daylayer has no server at all |
| Attachments uploaded to vendor servers for history | Default | N/A | | Daylayer keeps them local |
| Opt-in feedback with full thread | Report | N/A | | |
| Disable AI completely | Setting | HAVE | | "Off" / feature switch (ADR 0012) |
| Prompt injection: model output untrusted, no automatic actions | (Raycast: Auto mode reviews) | HAVE (principle) | | Cards for every change and sending, no "always" in chats with text of others, limits and a log (ADR 0026) |
| Claude runs with no tools, empty folder | (Raycast: tools on) | HAVE | | Stays so ([ADR 0026](adr/0026-ai-tools-and-permissions.md)) |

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
