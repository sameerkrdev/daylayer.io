# Raycast videos

What 13 Raycast videos show (frames and captions looked at 2026-12-22), for [21-raycast-parity.md](21-raycast-parity.md). Sizes are estimated from video frames.

## Raycast video analysis (frames + captions)

Date: 2026-12-22. Source: 13 YouTube videos (main video + 12 linked from the Raycast manual).
Captions from YouTube auto/English subs (`v_<id>/captions.txt`), frames from 720p downloads
(`v_<id>/sheets/*.jpg` contact sheets, main video also `full/` and `burst/`). All 13 fetched.
Three downloads first failed with HTTP 403 on the AV1 stream and worked on the h264 stream.

Size numbers are estimates read off 1280x720 video frames. The video shows a scaled, retina
recording, so treat pixel values as proportions converted to a ~750x475 logical window.

---

### 1. Per video

#### 1.1 102 Things You Can Do With Raycast 2.0 (main)

- URL: <https://www.youtube.com/watch?v=G7_7F_FBqQE> , 6:53
- A fast montage of 102 numbered features, each with an on-screen label ("1. Launch applications"
  ... "102. Throw confetti"). Mostly Raycast 2.0 on macOS (floating footer pills, no header
  divider), with many clips from Raycast for Windows (Ctrl keycaps, footer bar, header divider,
  Windows Settings / Control Panel results). Covers root search, files, clipboard, emoji/GIF,
  dictation, window management, hyper key, aliases/hotkeys, snippets, Quick AI, notes,
  calculator, calendar/meetings, camera, quicklinks, screen capture, AI chat/agents, app
  quitting, AI text fixes, uninstall, focus, store, extensions, world clock, display presets,
  image convert, translator, fonts, color picker, cloud sync, tags, menu bar, Notion, system
  settings, typing practice, menu bar item search, custom agents, AI profile/memory, OCR, QR,
  skills, AI extensions, screen awareness, confetti.
- Key caption quotes: "Search for files by their name or by their content." "Navigate your
  computer to look for them." "Keep a history of your clipboard and organize it how you like
  it." "Rename the stuff you copied or edit their content." "Search for emojis with AI."
  "Dictate from anywhere ... In any language. With multiple styles. And always remember
  everything you said." "Arrange windows in 58 predefined ways." "Turn caps lock into hyper key.
  But don't lose your ability to scream." "Give nicknames to your apps. Or commands." "Save
  reusable blocks of text. And increment them with dynamic placeholders." "Ask AI quick
  throwaway questions. Or follow up to know more." "Do simple math, complicated math, convert
  between units, perform date calculations, percentage and discount calculations, and keep a
  history of everything." "Associate a single key with a command. Or a double tap that takes
  you to your most used folder." "Search screenshots by content." "Join meetings
  automatically." "Create quick links for your favorite websites, your most used files, or
  folders. And even app deep links." "Quit applications. Force quit ... Automatically quit ...
  Or quit all applications at once." "Uninstall applications." "Start a focus session."
  "Switch your display resolution." "Convert images." "Copy finder path." "Pick a color. And
  convert it to any format." "Keep quick access stuff in the menu bar." "Search for commands in
  any app. And pin your favorites to the top." "Read text from images. Or decipher QR codes."
  "Share what you're seeing with AI. Or just a part of it."

#### 1.2 File Search in Raycast

- URL: <https://www.youtube.com/watch?v=nQl8Wrue3oQ> , 1:21
- Root search with a Files section, the dedicated Search Files command with list + preview +
  metadata, `C:\Users\` path browsing, type filter dropdown (All Types, Directory, File,
  Archive, Document, Image, Video), video preview with play bar, and the file action panel
  (Open, Show in Finder, Quick Look, Open in Terminal, Open With..., Show Info in Finder,
  Share..., Save as Quicklink, Open File Search Settings).
- Quotes: "pressing command or control arrow down will yank you directly to the file search
  result section". "you can type a slash and tap through folders for a keyboard-driven way to
  browse your file system. Or use a dot to filter results by file extension." "filter results
  via this drop-down on the top right, which you can modify by pressing command or control P."
  "For immediate access to a file or folder, save it as a quick link and add a hotkey to it."

#### 1.3 Clipboard History in Raycast

- URL: <https://www.youtube.com/watch?v=LIJLTKVXv38> , 2:00
- List/preview split with "Today" section, entries for text, image, font file, link, email,
  color (big color swatch preview). Information pane: Source app (with icon), Type, Times
  copied, Last copied, First copied, Characters, Words, Dimensions, Size. Settings page:
  Keep history for (1 Week / Unlimited), Text Recognition toggle, Disabled Applications (+),
  Commands table (Primary Action: Paste to Active App, Prefer pasting as plain text, Show
  visual information for links, Update history after action), Paste Sequentially, Reset Paste
  Sequence.
- Quotes: "Text, images, files, links, emails, and colors." "command or control P filters them
  by type. Search in the content works on images and screenshots, too, with text recognition."
  "enter pastes it into your active input field. ... command or control enter to copy it
  instead, which will move it to the top of the history. You can always swap these two
  actions". "rename an entry with shift command or control shift E, and delete it with control
  X". "copy text from image, and even copy text from QR code". "pin entries". "save it as a
  snippet". "the paste sequentially command pastes your history back one item at a time,
  advancing with each run".

#### 1.4 Snippets in Raycast

- URL: <https://www.youtube.com/watch?v=1e8YeKe-0tU> , 2:13
- Search Snippets (sections Today / Older, "All Tags" filter, info pane with Name, Tags,
  Content Type, Times Copied), search snippets over Gmail, Create Snippet form (text area with
  B/I/U/S/link/clear format toolbar, Name & Icon with icon picker, Organization, Keyword, Tags
  multi-select), "Save and Publish Snippet" for team, `{cursor}` placeholder, Snippets settings
  (Enable Snippet Expansion, Expansion Mode: Immediately / After Delimiter (keeping) / After
  Delimiter (discarding), Injection Delay, Response Time, Completion Sound).
- Quotes: "Raycast can insert them directly by replacing a keyword you type." "Your chunk of
  text goes here on the left, and then you can add a title and an optional icon and keyword."
  "Within curly brackets, you can add an argument to be filled in the moment of expansion, the
  contents of your clipboard, or define the position of the cursor". "customizing how and when
  they expand".

#### 1.5 Quicklinks in Raycast

- URL: <https://www.youtube.com/watch?v=sQuW4nv8XcM> , 1:53
- Quicklinks show as root results with kind "Quicklink"; Create Quicklink form (Link, Name &
  Icon, Open With dropdown, Tags); Open With action submenu (Default: Google Chrome, Others);
  folder quicklink with hotkey; "search youtube {copy}" style argument chip in the search bar.
- Quotes: "turn links to web pages, files, and folders into Raycast commands". "Raycast will
  automatically detect which app to open your link with most of the time, but you can change
  it manually in this drop down." "add tags to your quick links so they get grouped".
  "choose configure command from the action panel ... shift command comma". "enrich them with
  dynamic placeholders ... like when you want to have a search field to a specific website".

#### 1.6 Calculator in Raycast

- URL: <https://www.youtube.com/watch?v=yjZBteRD4vs> , 1:18
- The calculator card at the top of root search: expression left, result right, arrow between,
  small caption chips under each ("Miles"/"Kilometers", "Square Root"/"Twenty-Five",
  "Wednesday, 7 October"/"Thursday, 31 December"). Calculator History with pinned live entries.
- Quotes: "solve math expressions and handles unit conversions, currencies, dates, and time
  zones all in natural language. It's a special command. You will always find it in root
  search." "your expression appears on the left and the answer on the right. You can press
  enter to copy the answer". "everything you use the calculator for is saved in the calculator
  history command. You can even pin results like currency conversions in there. They will
  always be up to date."

#### 1.7 Window Management in Raycast

- URL: <https://www.youtube.com/watch?v=Ei1RIZCrZN8> , 2:20
- 50+ commands in root; settings page (Window Gap, Screen Gap, Cycling "Cycle ½, ⅔, and ⅓" /
  "Cycle Displays", Respect Stage Manager, Presets [Apply Preset], System Spaces Shortcuts
  [Replace Shortcuts], Create Command, Create Layout, commands table with alias/hotkey/enable);
  Create Command form (Name, Size W/H in % or auto, Offset X/Y in pt, "Use preferred gap
  settings", 3x3 position grid, live preview of the window on a screen mockup, display name).
- Quotes: "It will always affect the front-most window of the active application." "applying a
  preset that will create hotkeys for the most popular commands like left and right half,
  center, and maximize." "press the same hotkey consecutively to cycle a window through
  different sizes." "create window layouts. These are commands that will position specific apps
  in specific parts of your screen all at once."

#### 1.8 Settings in Raycast

- URL: <https://www.youtube.com/watch?v=Q-JyyaKYX2M> , 2:35
- Settings window: sidebar with search, account row, group 1 (General, Launcher, Shortcuts,
  Keyboard, Cloud Sync, Advanced, Organizations, About), group 2 built-in extensions (AI, Apple
  Shortcuts, Applications, Browser, Calculator, Calendar, Clipboard History, ... Window
  Management), group 3 third-party (Coffee, Downloads Manager, Video Downloader, GitHub...).
  General page: Open at Login, Show in Menu Bar, Raycast Hotkey, Appearance (Follow System
  Appearance, Theme "Raycast Dark", Theme Studio), Window Mode Compact vs Expanded (two
  thumbnails). Shortcuts page: a table of every command with Add Alias / Record Hotkey and a
  category filter. Cloud Sync empty state: big icon, title, text, toggle.
- Quotes: "press command comma on a Mac or control comma on Windows." "each tab will allow you to
  configure a specific default Raycast extension". "While you're inside a command ... option
  command comma ... will take you directly to its extension page in settings." "On the top left
  corner, there is a search bar that will allow you to look for any configuration you need
  globally." "On the top right corner of any extension tab ... there's a toggle to disable it,
  which will turn it off completely, removing it from the root search and disabling any
  shortcuts". "the export section in the advanced settings page will let you schedule
  password-protected backups".

#### 1.9 Shortcuts in Raycast (hotkeys and aliases)

- URL: <https://www.youtube.com/watch?v=C0oOsjmXduY> , 3:01
- Action panel "Configure Command" submenu (Open Command Settings, Set Hotkey..., Set
  Alias...), Set Hotkey popover ("Press ⌫ to delete", keycaps, "or click keys to edit further
  (i)", "e.g. ... Single Key" hint, footer: command icon+name, Back Esc, Close ↵), alias chip
  in results ("Notion Calendar [c]").
- Quotes: "There are two types of shortcuts, hot keys and aliases." "almost anything you can get
  as a result here can have a shortcut." "any combination of one or more modifiers plus a key
  or even a modifier key double press. You can also use F keys on their own". "when you search
  for that alias in root, you'll always see the command associated with it first. And a tag
  with the alias will be displayed alongside its name." "save the file or folder as a quick
  link and then add a shortcut to that quick link". "set your caps lock key or any other
  modifier key as the hyper key".

#### 1.10 Raycast can now see your screen (Screen Awareness)

- URL: <https://www.youtube.com/watch?v=_eHOl-KyY6I> , 4:28
- Onboarding page "Set Up Screen Awareness" (icon, title, description, permission rows with
  "Granted" state, Hotkey row, footer Dismiss / primary action). AI chat with a window
  attachment card; clicking it shows App, Document, Capture Type, Selection, Included. Screen
  Awareness settings: Send Focused Window / Screen Area / Screen / Selected Text to AI.
- Quotes: "it's much more than just a screenshot. It can read from your apps." "by default we
  recommend double tapping the right command key." "the focused control that is the thing your
  mouse or cursor is pointed at." "there is a command that sends a screen area to AI. It
  basically lets you draw an area, screenshot it, and send it straight to AI ... I don't need to
  pollute the clipboard history". "you can also decide whether it sends screen awareness to AI
  chat or quick AI."

#### 1.11 Raycast can now use your browser for you

- URL: <https://www.youtube.com/watch?v=mBZ6RCz3t8g> , 5:46
- Browser extension acting in tabs: tweeting, bulk downloads, form filling from snippets.
  Bottom bar in the page "Raycast is using this tab" with Pause and Take over buttons.
- Quotes: "filling in forms, clicking through flows, searching for things, posting on your
  behalf". "for everything that's sensitive, like sending a post or making a purchase, it will
  gracefully either ask you before acting or hand it back to you". "If it needs more context, it
  can get it from your quick links, snippets, clipboard history, notes".

#### 1.12 First Look at Raycast Agents

- URL: <https://www.youtube.com/watch?v=OlB1Eu1BvTc> , 3:59
- Separate coding agent app: import projects wizard, MCP connector catalog, threads, diff view,
  PR + auto-fix prompt, artifacts, multiplayer chat. Mostly out of scope for a launcher.
- Quotes: "a fully featured coding app, free for individuals, that you can use your existing AI
  subscriptions in." "You can point it to a repo, manage work trees, run a terminal, check
  diffs." "Any agent can create rich interactive pages that gets a URL you can share".

#### 1.13 Introducing Raycast Dictation

- URL: <https://www.youtube.com/watch?v=RUh1KDgSOsc> , 9:14
- Dictation pill (small dark rounded rect with live waveform, bottom center of the screen),
  dictate into Raycast Notes / Slack, Dictation settings (stats WPM / time saved / total words,
  Microphone: Use System Default, Microphone Priority list; General: Language Auto, Output
  Action "Paste to Active App", Sound Effects, Mute While Recording, Finish and Cancel Shortcuts
  "↵ / Esc", Show Warning Before Canceling; Personalization: Custom Instructions, App Context,
  Vocabulary token field; Styles: Auto Styling, New Style form with Name & Icon, Organization,
  Prompt, Apps & Websites).
- Quotes: "an onboarding screen will show up, so you can grant the necessary permissions. And
  here, you can set a hotkey." "styles. They basically allow you to set custom instructions ...
  you can have them fire automatically by assigning a style to specific apps and websites".
  "you can create a blank style that has nothing but a name ... you can have multiple hot keys".
  "if you just dictate without having a text input focused, the transcription will
  automatically get copied to your clipboard". "with dictation history, you'll also find a list
  of everything you've dictated".

---

### 2. Feature and flow list (deduplicated)

Launcher core

- Root search: one list of apps, commands, quicklinks, system settings, AI commands, files;
  sections "Suggestions"/"Commands" when empty, "Results"/"Files"/"Use '<query>' with..." when
  typing. Kind label right (Application, Command, AI Command, Quicklink, Shortcut, AI Extension,
  Windows Settings, Control Panel, Menu Bar Command).
- Fallback commands: "Use '<query>' with..." section (Search Files, Google Search, AI Chat, Define
  Word, Translate) with a gear to configure; Enter runs the query through the selected one.
- Quick AI: Tab in root sends the query to Quick AI (hint "Quick AI ⇥" right of the search bar).
- Inline answers in root: calculator card, unit/currency/crypto conversion, dates ("days until 31
  dec"), time zones ("time in tokyo", "diff new york paris" = 6 hours), percentages ("25% off
  399"), color codes (#966A5E with swatch and "Copy Color as..." Hex/Hex with Alpha/RGBA/RGBA %/RGB
  CSS/HSL), quick translate ("barbell in french" → haltère).
- Calculator History with pinned, auto-updating entries.
- Ctrl/Cmd+↓ jumps to the Files section of root.
- Aliases: chip after subtitle in results; alias match ranks first.
- Hotkeys per command: combos, single key, F keys, double tap of a modifier; keycaps shown after
  title in results.
- Hyper key: map Caps Lock (or any modifier) to all four modifiers; option "Include Shift";
  "Replace occurrences of ^⌥⇧⌘ with ✦"; quick-press Caps Lock still toggles caps.
- Configure Command (Cmd/Ctrl+Shift+,): Open Command Settings, Set Hotkey, Set Alias.
- Open extension settings from any command (Cmd+Alt+, / Ctrl+Alt+,).
- Navigation bindings setting (Emacs ^B ^F ^P ^N), Page Navigation Keys (Square Brackets).
- Per-command onboarding page (permissions + hotkey + primary action).

Files

- File search by name and content; preview (folder icon, text, image, video with play bar) with
  metadata (Name, Where, Type, Size, Created).
- Path browsing: type `/` or `C:\Users\` and Tab through folders; `.ext` filter.
- Type filter dropdown (All Types, Directory, File, Archive, Document, Image, Video), Cmd/Ctrl+P.
- Actions: Open, Show in Finder/Explorer, Quick Look, Open in Terminal, Open With..., Show Info,
  Share..., Save as Quicklink, Copy path, Open File Search Settings.
- Copy Finder path → HUD with the path.

Clipboard

- History of text, images, files, links, emails, colors; sections Pinned/Today/This Year.
- Search by content and name; OCR on images; type filter Cmd/Ctrl+P.
- Enter = Paste to active app (label shows app name "Paste to CleanShot X"), Cmd+Enter = copy
  (swappable).
- Pin (Ctrl+.), rename (Ctrl+Shift+E inline popover with Clear/Save), edit content (push to form,
  "Entry saved" toast), delete (Ctrl+X), Paste and Keep Window Open, Paste as Plain Text, Copy
  Text from Image, Copy Text from QR Code, Save as Snippet.
- Paste Sequentially / Reset Paste Sequence.
- Settings: Keep history for, Text Recognition, Disabled Applications.

Text expansion and links

- Snippets: Create Snippet form, keyword auto-expansion, Search Snippets with paste, tags, icon,
  team library, placeholders `{cursor}`, `{clipboard}`, `{date}`, arguments; expansion modes.
- Emoji as snippet keyword (Save as Snippet from emoji picker).
- Quicklinks: URL/file/folder/app deeplink, Open With app, tags, placeholders (`{copy}` argument
  chip in search bar), hotkey/alias.

Pickers

- Search Emoji & Symbols grid with category dropdown; AI emoji search ("AI Results"); actions
  Paste, Copy, Paste and Keep Window Open, Copy Unicode, Copy All Emojis from Section, Save as
  Snippet.
- GIF search grid (5 columns, titles under thumbnails), Slack emoji grid with `:names:`.
- Google Fonts grid (font name rendered in its own face), "All Categories (1428)".
- Color picker (screen eyedropper → HUD "Copied color #966A5E to clipboard").

Windows and apps

- 58 window commands (halves, thirds, fourths, sixths, centers, maximize, move to display),
  cycling, gaps, presets, custom commands (size/offset/position grid), layouts.
- Quit, Force Quit (from action panel), Enable Auto Quit per app (timeout 3/5 min), Quit All
  Apps, Quit All Apps Except Frontmost.
- Uninstall app: list of app + leftover files with checkboxes and sizes, "7 of 7 files selected
  1.5 GB", confirm dialog, HUD "Uninstalled GarageBand".
- Search Menu Bar Items of the frontmost app (path "Pixel → New Live Filter Layer"), Pin Item.
- Display presets (resolution switch) → HUD "Display Preset Loaded".
- System settings search (Display, Brightness, Color Profile ... kind "Windows Settings").

Capture and media

- Screenshot search with OCR (Search Screenshots grid, "Today at 11:35 AM").
- Screen recording / screenshot commands (CleanShot, QuickTime integrations).
- Open Camera (mirror window, Take Photo, auto camera preview before meetings).
- Convert Images (Finder selection → format list → "Convert to JPEG").

Productivity

- My Schedule (calendar agenda: "Good Afternoon! You have one event planned", Next Up,
  Today/Tomorrow sections, filter "All Calendars"), join meeting from root ("Team Meeting Starts
  now" on top of root), auto-join meetings, camera preview.
- Raycast Notes: floating note window (toolbar, title, "0 characters", format button), dictate to
  note, notes on iOS.
- Focus sessions: form (Goal, Duration, Mode Block Apps & Websites, Block list), floating
  control bar (Pause/Resume, Complete, ..., drag handle), snooze menu 1/2/5/10 min/Indefinitely.
- Translator (two panes, language dropdowns, swap, word/char count, speaker), custom translate
  commands, quick translate in root.
- World clock and time-zone diff in root.
- Typing practice.
- Downloads Manager, Coffee (caffeinate), Video Downloader (third-party).
- Menu bar commands (weather, etc.).
- Confetti.

AI

- Quick AI (inline answer view with follow-up; "Paste Response ↵").
- AI Chat window: model picker (Auto, Claude, Gemini, GLM...), reasoning level, @ AI extensions
  (Terminal, Browser, Calculator, Calendar, AI Chat, Clipboard, File Search), tool call steps
  ("Used Get Weather and GPT Image 2"), confirm before running shell commands ("Always allow"
  toggle, Decline/Accept), chat titles auto-named.
- AI Commands: Fix Spelling and Grammar, Quick Fix (inline, HUD "Quick fixed"), Improve writing,
  Proofread, Explain, Find Bugs in Code.
- Custom AI agents (Name & Icon, Model, Instructions, Organization) with hotkeys.
- AI Profile ("Context you want available in all conversations") and Memory ("Update Memory").
- Skills (SKILL.md folders), auto-loading of skills and extensions.
- Screen awareness: send focused window / area / screen / selected text to AI; double tap right
  Cmd; attachment card with captured context.
- Dictation: hotkey, waveform pill, languages, styles per app, custom instructions, vocabulary,
  history with search, Dictate to Note, copy to clipboard when no field focused, stats.

Platform

- Extension Store (list with installs/downloads, categories, "Show Details", detail page with
  screenshots carousel, commands list, README link, contributors, categories, Install
  Extension).
- Create Extension form (Organization, Title, Description, Platforms, Categories) and AI-built
  extensions.
- Settings: global search, per-extension pages, disable toggle, Shortcuts table, Cloud Sync
  (Mac, PC, iPhone) with per-category sync checkboxes, password-protected scheduled backups.
- Tags on snippets and quicklinks.

---

### 3. UI/UX details (estimates)

Main window (v2 macOS)

- About 875x555 px in the 1280x720 frame, ratio ~1.58 (likely ~750x475 logical). Settings has a
  "Window Mode: Compact / Expanded" option; compact shows only the search bar until you type
  (from the thumbnails, not seen in action).
- Corner radius large: ~24 px in frame, ~20-22 logical. Thin light 1 px border at low opacity.
  Background dark, translucent with blur (the Google Flights page shows through as a gray wash).
- No divider under the search bar on v2 macOS. Windows build has a 1 px divider under the search
  bar and above a full-width footer bar.

Search bar

- Height ~13% of the window (~60 px). Left: Raycast logo in root, back chevron `‹` in a pushed
  view (Windows: `←` in a small rounded square). Input text ~18-20 px, placeholder "Search for
  apps and commands..." in muted gray. Right: "Quick AI ⇥" hint (muted text + keycap) in root, or
  a filter dropdown in pushed views ("All Types", "All Categories", "All Tags", "Sort by Path",
  "All Calendars", "GIPHY GIFs") with a leading icon and chevron. On v2 macOS the dropdown is
  borderless text; on Windows it is a bordered button.
- Arguments: a quicklink with a placeholder shows an inline chip in the search bar ("search
  youtube [copy]").
- Selected query text is highlighted when reopening (select-all).

Sections and rows

- Section header: small muted label ("Results", "Files", "Suggestions", "Commands", "Today",
  "Pinned", "This Year", "Calendar Events", "Use 'x' with... ⚙"), sometimes with a count
  ("Results 1", "Results (7 items)").
- Row height ~8% of window (~38 logical). Icon ~22 logical, 12 px gap, title (primary, medium
  weight) then subtitle in muted gray on the same line (extension name or path like
  "~/Downloads"); file rows in split view show the parent path dimmed and the name bright
  ("Applications/Glaze (Internal)"). Accessories: alias chip, hotkey keycaps, small icon (e.g.
  a disk/keyboard glyph) then kind label right-aligned in muted gray.
- Selection: rounded rectangle (radius ~8-10), lighter neutral fill (~8-10% white), inset ~8 px
  from window edges, no accent color, no left bar. In grids: warm tinted fill with a light
  (cream/yellow) 1.5 px border.
- Real app/file icons (folder blue, file-type icons, app icons). Commands use colorful
  squircle icons per extension.
- The list scrolls under the footer; last row fades out under the floating pills.

Footer (v2 macOS)

- No bar. Bottom-left: floating pill showing the current command icon + name ("Search Files",
  "Search Emoji & Symbols – Distorted Face", "Uninstall GarageBand"); in root it is a small
  round button with a "≡" glyph. Bottom-right: floating pill "Primary action ↵ | Actions ⌘ K".
  Pills ~30 logical high, radius full, translucent dark with blur, ~8 px from edges. Primary
  action label is contextual: "Open Application", "Open Command", "Open Quicklink", "Copy
  Answer", "Paste to CleanShot X", "Join Meeting", "Take Photo", "Uninstall Application" (red),
  "Install Extension", "Restart Practice", "Copy Translation".
- Temporary status replaces the left pill: "● Pinned entry" (green dot), "● Entry saved",
  "● Copied QR code to clipboard".
- Windows footer: full-width bar, command icon + name left, "Paste ↵ | Actions Ctrl K" right,
  "Actions" in a subtle filled chip.

Preview / metadata pane

- Split ~40% list / 60% detail with a thin vertical divider. Detail top: big preview (folder
  icon ~1/3 of pane width, rendered text in monospace for text/markdown, image thumbnail on
  white card, color swatch, video with play bar, QR image). Bottom: "Metadata"/"Information"
  label then key/value rows (label left muted, value right aligned), separated by thin lines.

Action panel

- Anchored to the bottom-right above the footer, ~47% of window width, height fits content.
  Elevated surface (lighter than window), radius ~10-12, soft shadow. Top: muted title = the
  selected item name (truncated). Rows: icon, title, right keycaps (each modifier its own small
  keycap: "Ctrl", "Shift", "↵"). Groups separated by a thin divider. Bottom: search field
  "Search for actions..." that filters as you type ("pin" → Pin Entry). Submenus replace the
  panel content in place (Configure Command → Set Hotkey..., Open With → app list with
  "Default" and "Others" sections and its own search).
- Inline popovers in the same spot: Rename Entry (field + Clear Esc / Save ↵), Set Alias (field +
  command chip + Clear/Save), Set Hotkey (keycaps, "Press Backspace to delete", "or click keys to
  edit further", footer with command, Back Esc, Close ↵).

Forms (Create Snippet, Create Quicklink, Create Command, Focus, Create Extension)

- Pushed view, back chevron top-left, guide link top-right ("Snippets Guide", "Quicklinks
  Guide", "Open Documentation"). Two layouts: (a) snippet: big text area left (with formatting
  toolbar at its bottom) and stacked labeled fields right (label above field); (b) label-left /
  field-right rows centered in the window. Fields: dark filled inputs radius ~6, dropdowns with
  chevrons, tag tokens with ×, icon picker dropdown with search. Helper text under fields
  ("Include Dynamic Placeholders for context like the copied text or the current date" with the
  link styled blue). Submit is the footer primary action ("Save Snippet ⌘↵", "Create
  Extension", "Start Focus Session Ctrl ↵").
- Settings-style modal forms (New Agent, New Style, New Translate Command, Create Command):
  dialog over the settings window, title with icon top-left, label/field rows, Cancel and
  primary button bottom right with keycaps.

Grids

- Emoji/GIF/Fonts/Screenshots: square cells ~96 px in frame (~8 per row for emoji, 5 for GIF and
  fonts), radius ~10, label under GIF/font cells, section header with count. Empty area stays
  dark; no placeholder art.

Toasts / HUD

- HUD after closing the window: dark pill, ~1/4 of window width, centered horizontally where the
  window was, lower part of the screen, white medium text, subtle green-tinted border/glow
  ("Uninstalled GarageBand", "Display Preset Loaded", "Quick fixed", "Copied color ... to
  clipboard", path after Copy Path). Stays ~0.5 s then fades over ~0.4 s.
- In-window toast: replaces the left footer pill with a colored dot + text.

Dialogs

- Confirm alert centered inside the launcher window: small card (~38% of width), title bold,
  body text, two buttons side by side (Cancel neutral, destructive red text on red-tinted fill).
  Window content dims behind it.

Empty / zero state

- Empty query root shows "Suggestions" (recent/frequent) then "Commands". Calendar event that
  starts now pins on top of root ("Calendar Events: Team Meeting Starts now", primary action
  "Join Meeting").
- Settings empty page (Cloud Sync): centered big icon, title, one-line description, single
  toggle.

Settings window

- Separate window, ratio ~1.45. Left sidebar ~25%: search field at top, account row (avatar,
  name, "Account"), groups with colored squircle icons. Title bar: back/forward chevrons, page
  title, right side info icon and enable toggle for extension pages, "+" for add.
- Extension page: centered header (icon ~40 px, title, one-line description), then setting rows
  (title + gray description left, control right: toggle, dropdown, button), then "Commands"
  table: command name with › to expand, "Add Alias", "Record Hotkey", enable checkbox per row.
  Shortcuts page lists every command with the same columns plus a category filter.
- Window Mode picker uses image thumbnails (Compact / Expanded).

Other surfaces

- Floating note window (Raycast Notes): small panel with toolbar (pin/copy/+), centered title,
  close ×, "N characters" footer, format "T" button.
- Dictation pill: ~1/12 of screen width, dark rounded rect, animated waveform dots, bottom center.
- Focus bar: floating segmented control with text buttons and a drag handle.
- AI chat window: traffic lights, sidebar toggle, new chat, title + model subtitle, top-right
  shortcut and settings icons, composer "Ask anything, @ tools, or / for commands..." with + and
  send arrow.

---

### 4. Animations and motion

Measured from 12 fps bursts of the main video. The video is edited, so long waits are cut.

- Window open: appears within one 12 fps frame (≤ 83 ms). No visible scale or slide; at most a
  very short fade.
- Window close: instant in the cut; the HUD shows right after.
- Push to a sub-view (root → Uninstall list, list → edit form, root → Create Extension form):
  instant swap between two frames (≤ 83-125 ms). No slide animation visible. The search bar
  placeholder and the footer pills change with the view.
- Action panel open: short fade-in, about 100-150 ms (one semi-transparent frame at 8 fps). No
  visible slide or scale. Closing seems instant.
- Confirm dialog: fade in with the background dimming, ~100 ms.
- Selection move: instant per key press (no sliding highlight seen); preview pane updates on
  the same frame.
- Results update on every key press without visible transitions.
- HUD: appears instantly, holds ~0.4-0.5 s, fades out over ~0.4 s.
- Footer toast ("Pinned entry"): appears in place of the left pill; duration not measured.
- Dictation pill: continuous waveform animation while listening.
- Set Hotkey popover hint "e.g. ..." seems to cycle example combos ("Ctrl ⊞ A", "Single Key",
  "Single Step"), not confirmed.
- Confetti: full-screen particle burst.

Takeaway: motion is minimal and fast. Speed matters more than transitions.

---

### 5. User flows

Search a file → preview → action

1. Open launcher (hotkey). 2. Type a name; Files section shows real icons and paths. 3. Ctrl+↓
jumps to Files, or open Search Files for split view. 4. Type `/` or `C:\Users\` and Tab into
folders; `.pdf` filters by extension; Ctrl+P opens the type dropdown. 5. Preview + metadata on
the right. 6. Enter opens; Ctrl+K shows actions (Show in folder, Open With, Copy path, Save as
Quicklink...).

Create a snippet

1. Root → "Create Snippet" (or Save as Snippet from clipboard/emoji). 2. Type text left (with
placeholders like `{date}`, `{cursor}`, `{clipboard}`). 3. Name & Icon, Organization, Keyword,
Tags. 4. Ctrl+Enter "Save Snippet". 5. Type the keyword anywhere to expand, or Search Snippets →
Enter to paste.

Clipboard paste

1. Hotkey or alias for Clipboard History. 2. Most recent first, Pinned at top. 3. Type to search
content (OCR includes images); Ctrl+P filters type. 4. Enter pastes into the previous app (label
names it); Ctrl+Enter copies and moves to top. 5. Ctrl+K: Pin, Rename, Edit, Delete, Paste as
Plain Text, Copy Text from Image/QR, Save as Snippet.

Assign hotkey / alias

1. Search the item in root. 2. Ctrl+K → Configure Command (or Ctrl+Shift+,). 3. Set Hotkey...:
press keys (combo, single key, double tap); Backspace deletes; Enter closes. Set Alias...: type
alias, Enter saves. 4. Keycaps/alias chip appear next to the result title.

Window management

1. Search "left half" and Enter (acts on the frontmost window), or 2. open WM settings
(Ctrl+Alt+, from a WM command) → Apply Preset to get default hotkeys → turn on Cycling →
press the same hotkey repeatedly to cycle ½, ⅔, ⅓. 3. Create Command: name, size, offset,
position grid, Create. 4. Create Layout for multiple apps.

Quick AI question

1. Type a question in root. 2. Press Tab (Quick AI) or pick "AI Chat" fallback. 3. Answer view
pushes in with title + model, Markdown answer. 4. Type a follow-up in the composer. 5. Enter
"Paste Response" into the previous app.

Uninstall an app

1. Search the app → Ctrl+K → Uninstall Application. 2. List of app + related files with
checkboxes and sizes. 3. Enter → confirm dialog → Uninstall. 4. Window closes, HUD
"Uninstalled X".

Dictation

1. First run: onboarding with permissions + hotkey. 2. Press hotkey in any text field; pill
with waveform appears. 3. Speak; Enter finishes, Esc cancels. 4. Text is pasted (or copied if
no field is focused). 5. Dictation History keeps everything.

Pick and convert a color

1. Run Pick Color → eyedropper → HUD "Copied color #... to clipboard". 2. Paste the hex into
root → color card with swatch → Ctrl+K "Copy Color as..." list of formats.
