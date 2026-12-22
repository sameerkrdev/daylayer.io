# Launcher research: Raycast, Alfred, Paletro and their stores

Desk research, 2026-12-11, from the vendors' own pages, linked in each row. It describes what they say about their products; none of them was installed or tested. "Have" means built in Daylayer and checked offscreen, not tested by hand; see [progress](09-progress.md#command-palette--2026-12-11). Store pages were read for what kinds of tools people publish, not for every entry.

## Core features

| Feature and source | What it offers | Daylayer | Gap and where it belongs |
|---|---|---|---|
| [Calculator](https://www.raycast.com/core-features/calculator) | Maths, units, dates, time zones, currency, crypto, in plain language | Have, without crypto: also combined times, CSS sizes, relative dates, days between dates | Rates per hour in money, such as "8 dollars/hour in gbp"; CMD-004 |
| [Clipboard history](https://www.raycast.com/core-features/clipboard-history) | Text, images, colours and links; pin, filter by type; encrypted; three months on the free plan | Have: text and pictures, pins, pause, filter by kind, opt-in saving; everything copied with the GNOME companion | Encryption on disk, files: CLP-003 |
| [Snippets](https://www.raycast.com/core-features/snippets) | Saved texts with placeholders, keyword expansion in any app, JSON import | Have, typed into the app with the GNOME companion, else copied | Expansion while typing in other apps (CLP-032) needs research; import: CLP-026 |
| [Quicklinks](https://www.raycast.com/core-features/quicklinks) | Links, folders and searches with arguments, a library of ready ones, a chosen app | Have: quick links with `{query}` or named blanks, 95 sites with `!`, own sites | Filling in from the clipboard for links with blanks: CMD-018 |
| [File search](https://www.raycast.com/core-features/file-search) | By name, recent files, preview, open, copy, delete | Have, anywhere by name with hidden folders and other drives, also inside files where the desktop keeps an index | — |
| [Window management](https://www.raycast.com/core-features/window-management) | Halves, thirds, quarters, maximise, next display, restore; own layouts are paid | Have with the GNOME companion ([ADR 0009](adr/0009-companion-windows-and-clipboard.md)) | Restore the last position, own layouts: WRK-003, WRK-018 |
| [Emoji picker](https://www.raycast.com/core-features/emoji-picker) | Search, skin tones, `:` in any text field | Have: own window at the text cursor, typed in, skin tones | `:` in any text field: not possible without reading keys |
| [System](https://www.raycast.com/core-features/system) | Volume, lock, sleep, trash, show or hide apps | Have | — |
| [Calendar](https://www.raycast.com/core-features/calendar) | Next meeting on top, join the call, block time, email attendees | Missing | New: CMD-029. Reading GNOME's calendar needs research |
| [Notes](https://www.raycast.com/core-features/notes) | Floating notes in Markdown, by one hotkey; many notes; export | Partly: "note" adds to one file | NOT-001, NOT-009, NOT-012, NOT-014 |
| [Focus](https://www.raycast.com/core-features/focus) | Timed sessions that block chosen apps and websites; a floating timer | Partly: a timer with notifications off | SYS-016. Blocking apps needs the companion; blocking websites needs a browser extension |
| [AI](https://www.raycast.com/pricing) | Chat, commands on selected text, agents; paid, counted in credits | Partly: one question, or a command on selected text, with Claude's command line or Ollama | Chat with history, own commands: AI-023, AI-028 |
| Hotkeys and aliases for everything ([comparison](https://www.raycast.com/raycast-vs-alfred)) | Any command, app or script | Have | — |
| Themes, cloud sync, dictation, translator ([pricing](https://www.raycast.com/pricing)) | Paid | Missing, apart from light, dark and accent colours | NOT-039, AI-007, CLP-033. No Daylayer cloud |
| [Raycast for Windows](https://www.raycast.com/windows) | The same core, and one list of games from several launchers | — | Games: as a community extension |

## Alfred and Paletro

| Source | What is different there | Decision for Daylayer |
|---|---|---|
| [Alfred](https://www.alfredapp.com/): workflows | Building blocks joined without code; a JSON-driven page toolkit | AUT-013 and AUT-021, after the extension protocol |
| Alfred: file buffer | Collect files from several searches, then act on all | Have ("File collection") |
| Alfred: universal actions | Act on whatever is selected | Have for text (Ctrl+T) and files |
| Alfred: contacts, email, music library | Search and act | Missing; good first community extensions |
| [Paletro](https://appmakes.io/paletro) | A command palette for **other** apps: lists the menu commands of the app in front | Not planned. It would need access to other apps' menus, which Wayland does not give; the accessibility bus might, and is not researched |
| [Paletro documentation](https://appmakes.io/paletro/docs/#/), [extensions](https://appmakes.io/paletro/docs/#/Extensions) | A folder with `manifest.json` and any executable file, packed as `.pext` and dropped on the settings window. Its authors call the support weak | The manifest and "any executable" idea matches our scripts. Installing from a file by hand stays possible with our store |

## What people publish: store categories

| Category | Examples on the page | For Daylayer |
|---|---|---|
| [Popular](https://www.raycast.com/store/popular#list) | The most installed extensions | The list to look at first when choosing what to build next |
| [Developer tools](https://www.raycast.com/store/category/developer-tools) | GitHub, GitLab, recent editor projects, terminal, Docker | Built in: Git projects, ports, containers, services. GitHub and GitLab: extensions |
| [Design tools](https://www.raycast.com/store/category/design-tools) | Colour picker, Figma files, icon search, image compression, screen ruler | Built in: colour picker, image conversion. Ruler: SYS-012. Others: extensions |
| [Productivity](https://www.raycast.com/store/category/productivity) | 1Password, browser tabs, ChatGPT, Spotify | Built in: media control. Others: extensions |
| [Project management](https://www.raycast.com/store/category/project-management) | Linear, Jira, ClickUp, Notion, Todoist, Airtable | Extensions: each needs an account |
| [Time management](https://www.raycast.com/store/category/time-management) | Year progress, world clock, time tracking, reminders, meetings | Built in: world clock, reminders. Others: extensions |
| [Pomodoro timer](https://www.raycast.com/store/category/pomodoro-timer) | Focus and break rounds, statistics | Built in: focus time. Rounds and breaks: NOT-030 |
| [Translation](https://www.raycast.com/store/category/translation) | Translate text with several services | Built in: opens Google Translate, or asks the AI |
| [Transcript](https://www.raycast.com/store/category/transcript) | Speech to text, text from a screen area | AI-001, AI-006 to AI-010 |
| [Work from home](https://www.raycast.com/store/category/work-from-home) | Meetings, chat status and similar | Extensions |
| [AI](https://www.raycast.com/store/category/ai) | ChatGPT, Claude, Gemini and Perplexity with the user's own key | Claude and Ollama built in; others as extensions |

Nearly every store entry is a list of results from one service, with actions. So the first version of the extension protocol needs lists, detail pages, forms, actions and stored settings, and little else.

## UNFCK: a list of small tools

[unfck.site](https://unfck.site/) (read 2026-12-11) calls itself 760 free tools that run in the browser, without uploads or accounts. That fits our local-first rule, and its [tool list](https://unfck.site/tools) is a good place to look for what to build next. The site does not name an open-source license, so it is a source of ideas only, not of code.

| Its categories (number of tools) | Daylayer | Module |
|---|---|---|
| Text (87), Developer (84), Security (42) | 34 text tools, hashes, JSON, JWT, generators | CMD, CLP |
| Images (76) | Convert, resize, editor, screenshots | MED, CAP |
| Unit converters (66), Math (63), Calculators (45), Date and time (18) | Calculator, units, dates, currency. No statistics, loan or tax calculators | CMD |
| Data and sheets (47), Documents (19) | Table to Markdown or JSON only | New idea, for extensions |
| PDF (42) | Join only | MED |
| Audio (33), Video (27) | Extract sound, smaller MP4, GIF; not tested | MED |
| Web and SEO (26) | None | For extensions |
| Colour and design (25) | Colour picker and codes; no contrast check or gradients | SYS, CAP |
| Generators (24) | QR codes, passwords, UUIDs, filler text; no barcodes | CMD |
| Files and archives (16) | ZIP, extract, checksum, rename | FIL |
| Device tests (11) | None: keyboard, microphone, webcam and screen tests | SYS, new idea |
| Productivity (9) | Timers, to-do, notes; no invoices or whiteboard | NOT |

Two of its ideas to keep: one search box over every tool in plain words, and an error message that says what went wrong and what to try instead.

## How other stores work

| | Raycast | Vicinae | Flow Launcher | Raycast script commands |
|---|---|---|---|---|
| Source | [Publishing guide](https://developers.raycast.com/basics/publish-an-extension), [store rules](https://developers.raycast.com/basics/prepare-an-extension-for-store), [security](https://developers.raycast.com/information/security) | [extensions repository](https://github.com/vicinaehq/extensions) | [plugins manifest](https://github.com/Flow-Launcher/Flow.Launcher.PluginsManifest) | [script-commands](https://github.com/raycast/script-commands) |
| Where the code is | One public repository, MIT | One public repository | Each author's own; the repository holds a JSON entry with a download link | One public repository |
| How to publish | `npm run publish` signs in to GitHub and opens a pull request | Pull request | Pull request with the entry | Pull request |
| Checks | CI (manifest, icons, build, author), then review by staff and community | Review by maintainers, then an automatic build | Review by maintainers against a policy | Review; shell scripts pass ShellCheck |
| After the merge | Built and uploaded to the store automatically | Built and published automatically | The app reads the list | Users copy files by hand |
| Running | One Node process, a worker thread for each | Node workers | Separate programs or .NET plugins | Any script |
| Sandbox | No limits on files or network | None stated | None stated | None |
| Updates | Automatic | From the store | From the store | By hand |

What makes Raycast's way work, and can be copied without a company:

1. **One command to publish.** The pull request is opened for the author.
2. **The source of every extension is public**, so anyone can fix one by pull request. Its owners are asked to approve.
3. **Written rules with good and bad examples** for names, descriptions, icons and screenshots. Few reviews are about taste.
4. **Machines check first**, people second.
5. **No server for authors.** The store hosts the build.

What we do differently: no account to install or publish beyond GitHub, permissions shown before installing, no background downloads, updates on request. The proposal is [ADR 0010](adr/0010-community-extension-store.md).

## Already possible today

The palette runs any executable file in `~/.local/share/daylayer/scripts/` and reads the same header comments as Raycast's script commands (title, description, icon, package name, up to three arguments, silent mode, confirmation). Many of Raycast's community scripts are written for macOS and will not work; plain shell, Python and Node ones can.
