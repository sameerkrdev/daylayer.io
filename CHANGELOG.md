# Changelog

All notable changes are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and versions follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html). Only verified, shipped behaviour is listed.

## [Unreleased]

### Added

- Extensions ([ADR 0012](doc/adr/0012-features-as-extensions.md)): each palette feature belongs to an extension with its own switch in Settings, Extensions, which the palette command "Turn on extensions" opens. A new install has only apps, files, system settings, system commands and the calculator on. Checked offscreen with a new and a changed settings file; not tested by hand.

- Product, architecture and module documentation.
- Architecture decisions: C++20 + Qt 6 QML, one resident app process plus helpers, optional GNOME companion extension, own extension protocol (ADRs 0001, 0003–0005) and the research behind them.
- Open-source project files: license, contribution guide, code of conduct, security policy, engineering standards, CI checks and agent instructions.
- Screenshot overlay (Ctrl+Alt+S): frozen screen, rectangle, freeform and full-screen areas, markup tools, object editing, copy to clipboard and save to `~/Pictures/Screenshots`. Hand-tested on GNOME 50: opening, area selection, pen; the rest is not tested.
- Area recording (Ctrl+Alt+R) to MP4 with the `daylayer-recorder` helper (PipeWire and FFmpeg, NVENC or x264). The helper is measured; recording started from the overlay is not tested.
- Screenshot steps: numbers, letters (A, B … Z, AA) or plain dots, each with an optional text label beside it (type it as soon as the step is placed, or double-click the step later). Checked offscreen in the editor and in the saved PNG.
- Recording toolbar: pause and resume (paused time is left out of the video), drawing on the screen with the screenshot markup tools, a start position chosen in Settings, and a grip to drag it. Checked with a scripted recording on GNOME 50; not tested by hand.
- Disappearing drawings while recording: a disappearing pen, and a Disappear switch for nine other tools, with the time set on the toolbar or in Settings. The recording toolbar can be vertical. Checked offscreen; not tested by hand.
- Markup toolbars show the current tool's options in one aligned row, or in one narrow column beside the tools when vertical.
- The recording toolbar closes half a second after Stop, in the shape and place it has. Only a failed recording leaves a message.
- The recording toolbar stays above other windows on GNOME Wayland, by running as an X11 client. Always-on-top was checked on GNOME 50 with test windows; a whole recording is not tested by hand.
- Drawing tools have one-key shortcuts (L for line, A for arrow and so on) in the screenshot overlay, the image editor and while drawing on a recording. Change them in Settings, General. Checked offscreen; not tested by hand.
- Markup layers: bring a mark to the front or forward, or send it backward or to the back, with the Layer button of a selected mark or Ctrl+] and Ctrl+[ (with Shift: all the way). A mark now covers the ones before it whatever their kinds, on screen and in the saved image; before, text was always above shapes, and shapes above blur and images. Checked offscreen; not tested by hand.
- The mouse pointer shows what a drag will do: resize arrows on the capture area and on marks (following a turned mark), hands for moving and turning, a text cursor for the text tool. Checked offscreen; not tested by hand.
- Command palette (Ctrl+Alt+Space): starts apps, finds files by name, answers calculations, units, dates, time zones and colours, opens web addresses and searches, and runs system commands, terminal commands (`>`) and scripts. It has emoji, snippets, quick links, SSH hosts, running programs, a colour picker and opt-in bookmarks and clipboard history. Ctrl+K lists more actions, Ctrl+F adds a favourite, and any command can have an alias or, with `daylayer run <id>`, its own shortcut. Checked offscreen; not tested by hand.
- Command palette tools: use the selected or copied text (Ctrl+T) with 34 text tools, a QR code or large letters; preview a result (Ctrl+Space); "Open with..."; search inside files; recent files; Git projects; timers and reminders; keep the computer awake; groups that start together; network ports in use; facts about the computer; currency on request; passwords, UUIDs and other generators; `!yt`-style site searches; Wi-Fi, Bluetooth and power-mode commands; snippet placeholders; and a "What can I type?" page. Checked offscreen; not tested by hand.
- Command palette, more tools: 95 sites to search with `!` and your own in Settings; a keyboard shortcut or short name for any command, app or script; asking Claude or Ollama; weather and word meanings on request; file tools (rename, convert, compress, join PDFs and more); Wi-Fi, Bluetooth and sound devices; Docker containers, services and installing software; focus time, to-do list and notes; scripts that ask for arguments. Checked offscreen; not tested by hand.
- Logo and app icon, and a new look called Daybreak: indigo and sunrise orange, rounder windows and the Figtree font, in light and dark. The accent colour goes back to the new default, orange. Checked offscreen; not tested by hand.
- User's and developer's guide in `site/`, made for GitBook. Not published yet.
- Captures flash the selected area when the picture is taken or the recording starts. With the GNOME extension, GNOME no longer flashes when you only open the capture screen. Checked offscreen and in a headless GNOME 50; not tested by hand.
- Optional GNOME extension: switch, move and tile windows from the palette, and keep all copied text in the clipboard history. Tested in a headless GNOME 50; not tested by hand.
- Links and web searches use the system's default browser and that browser's own search engine. Both can be changed in Settings, Command palette.
- Choose what is in a capture, in Settings: the mouse pointer and Daylayer's toolbars, separately for screenshots and videos. With the toolbar left out of videos, it hides when there is no room for it outside the recorded area, and the recording shortcut pauses and shows it. Checked offscreen; not tested by hand.
- Opening Daylayer shows its window with the dashboard; the palette stays on its shortcut. Starting at login shows no window. Checked offscreen; not tested by hand.
- Image editor (palette command "Open an image in the editor", or Edit in the screenshot overlay): markup, a solid, gradient or picture background, padding, rounded corners, shadow, social-media aspect ratios, and Copy or Save as PNG, JPEG or WebP. Checked offscreen; not tested by hand.
- Code screenshots (palette command "Code screenshot"): code with a title, 16 languages and six light and dark themes, framed and exported like any image. Uses KSyntaxHighlighting. Checked offscreen; not tested by hand.
- Screenshot overlay Frame button: captures go out on the chosen background with padding, corners and shadow. Checked offscreen; not tested by hand.
- Settings window (palette command "Daylayer settings"): dashboard of modules with on/off switches and shortcuts, theme and accent colour, run at login, and options for the palette, screenshots and recording. Rendered and checked offscreen; not tested by hand.
- Recording: the webcam is sized in pixels or percent, with a lock for its shape, or by its corners, also while recording. Pictures such as a logo go on the video, over or under the webcam (checked offscreen only).
- Recording sources: an area, a screen, a workspace (the video keeps its last picture while you are on another one), all screens, windows, or no screen; with the webcam, the microphone and the computer's sound in any combination. The webcam can be moved, resized and shaped on the capture screen. Frame rate, quality, largest size, H.264, H.265 or AV1, and a countdown can be chosen. While recording, the toolbar mutes sounds and the webcam shows on the screen, where it can be dragged. A GIF and separate sound tracks can be saved too. Checked with stand-in devices and screens; not tested by hand.
- Smart Files plan (`doc/16-smart-files.md`): File Florist research and 34 FIL + 6 AI requirements. Specified only, not implemented.
- Scrolling screenshots: press Scroll under the area, or drag the area to the bottom of the screen and hold it, and Daylayer scrolls down and joins everything into one tall picture until you press Stop or the page ends. Or scroll yourself with the mouse button next to it. The desktop asks for permission first. Checked in a headless GNOME 50; not tested by hand.
- Shortcuts are set in Daylayer: with the GNOME extension on, the extension takes the keys, so they work everywhere without GNOME asking, the keys for the palette, screenshots and recording can be changed on their Settings pages, and keys that something else already uses are shown in red. Without the extension, nothing changes. Not tested by hand ([ADR 0014](doc/adr/0014-shortcuts-through-the-companion.md)).
- The Extensions page is a store: a search, On and Off filters, best match or name order, and a page for each extension with pictures, what to type, what it needs, whether it goes online, and its settings explained. Community extensions are not there yet. Checked offscreen; not tested by hand.
- File search finds hidden files and folders, and files on mounted drives. It leaves out system and build files you rarely look for: packages and build output, caches, programs' own data, the trash, Windows and macOS system folders on drives, and files such as *.pyc. In Settings, Command palette, you can turn that off, leave out more by name, path or ending, or search the whole computer. Unit tested; not tested by hand.
- Emoji over any app: Ctrl+Alt+E opens the emoji and symbols page, and Enter copies. It's part of Everyday tools, and its keys are set on that extension's page. Not tested by hand.
- Clipboard history keeps pictures too, pins clips, pauses, and keeps 100 clips for 30 days (both can be changed). It can be saved to be there after a restart, in a folder only you can read. Ctrl+Alt+V shows it over any app. Unit tested; pictures through the GNOME extension and the rest by hand not tested.
- With the GNOME extension, the emoji picker and the clipboard history open at the text cursor (else at the pointer), and Enter types the emoji or text clip into the box you were typing in, through GNOME's input method, without the clipboard ([ADR 0015](doc/adr/0015-typing-through-the-input-method.md)). Not tested on a real desktop.
- Emoji and the clipboard history open in a small window of their own, as on Windows, with Emoji and Clipboard tabs and a search field. Emoji come in groups, with symbols such as arrows in the last one. Clips are cards with a star to pin and a bin to remove, and Clear all and pause at the top. Rendered offscreen; not tested by hand.
- The picker window has a **Snippets** tab: Enter types a snippet into the app where the GNOME extension can, and a snippet with `{argument}` asks for it in the search field. **Snippets** in the palette opens it. Rendered offscreen; not tested by hand.
- Emoji skin tones: the hand at the top of the emoji tab picks one, kept for next time, for the 322 emoji that take one.
- The clipboard history filters by kind (all, text, links, pictures, colours), with a swatch for colours and an icon for links.
- Quick links take named blanks such as `https://github.com/{owner}/{repo}`: each typed word fills the next one, the last takes the rest.
- The calculator reads more: `1 hour 20 min in min`, `16 px in rem`, `next friday`, `monday next week`, `end of month`, `days in february`, `days between 1 jan and 1 mar`, `1700000000 to date`, and questions such as `what is 20% of 80` or `2 + 2 =`.

### Changed

- Screenshot and screen recording are off until turned on in Settings, Extensions. Before, they were on.

### Fixed

- `2027-03-01 - 2026-12-21` gave −36 (the numbers subtracted); it now gives the 70 days between the dates.
- Shortcuts: GNOME no longer asks to confirm Daylayer's keys after every login and after the screen is unlocked, and Settings no longer sends you to GNOME Settings for them, while the GNOME extension is on. Daylayer now waits for the extension instead of handing its keys to GNOME meanwhile, and the extension answers Daylayer before it has noticed it. Not tested on a real login yet.
- Recording: pictures put on the video no longer come back in the next recording. A chosen picture now has its own bar with a trash button, as drawings do, and Delete takes it off too. Not tested.
- Screenshot overlay: a double-click right after selecting an area takes the screenshot with the pen or another drawing tool chosen too, as long as nothing is drawn yet. Before, it did nothing unless the select tool was chosen. Checked offscreen; not tested by hand.
