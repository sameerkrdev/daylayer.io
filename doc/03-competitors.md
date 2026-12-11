# Competitor research and differentiation

Desk research, 2026-12-10. This is a source-based feature comparison, not a hands-on benchmark. Each improvement is a proposed Daylayer requirement, not proof that another product lacks it. See [sources](11-sources.md).

| Product / source | What it provides and workflow | Daylayer opportunity |
|---|---|---|
| [PowerToys](https://learn.microsoft.com/en-us/windows/powertoys/) | Free open-source Windows utilities; enable modules, set shortcuts and invoke small focused tools. | Comparable modular architecture, but shared capture/media/notes artifacts and Linux-native UX. |
| [PowerToys Advanced Paste](https://learn.microsoft.com/en-us/windows/powertoys/advanced-paste) | Paste transformations, history access, format conversion, file output and optional AI. | Preview local deterministic transforms, explicit optional model, cross-module actions, no hidden network calls. |
| [Windows clipboard](https://support.microsoft.com/en-us/windows/apps/using-the-clipboard) | Win+V history, pinning and optional sync. | Richer search/collections and snippets; opt-in persistence, local storage, platform capability indicator. |
| [Snipping Tool](https://support.microsoft.com/en-us/windows/apps/use-snipping-tool-to-capture-screenshots) | Shortcut → capture → mark up/copy/save, text actions, recording and Clipchamp handoff. | Single native editor with OCR, backgrounds, redaction, recording handoff and offline subtitle export. |
| [Raycast](https://www.raycast.com/faq) | Search-driven launcher, file search, clipboard, snippets, window actions, notes, focus, calendar, AI, extension store; free and paid tiers. Extension code is open source, not the entire app. Feature by feature: [18-launcher-research](18-launcher-research.md). | Free local AI options, transparent permissions, consistent module workflows; open source throughout Daylayer. |
| [Alfred](https://www.alfredapp.com/) | Mac launcher: files, web, clipboard, snippets, workflows built from blocks, themes; some features need the paid Powerpack. | Everything free; script and extension store in one public repository. |
| [Paletro](https://appmakes.io/paletro) | Paid Mac app that lists the menu commands of the app in front in a palette. | Not planned: Wayland gives no access to other apps' menus. |
| [Vicinae](https://docs.vicinae.com/) | Native keyboard launcher, files, clipboard, calculator, commands, window integration, scripts and many Raycast extensions. | Direct competitor; avoid claiming first native launcher. Differentiate through capture editor, media pipeline, notebooks, unified jobs/artifacts and explicit platform matrix. Study its Qt/C++ design and extension compatibility limitations. |
| [CleanShot X](https://cleanshot.com/features) | Capture/scrolling, overlay, annotation, OCR, pinning, recording and sharing; optional cloud workflow. | Comparable quick capture-to-copy with local searchable library and shared editor; no mandatory account. |
| [ClearShot AI](https://www.clearshot.app/) | The exact supplied domain identifies a calendar/meeting prioritization assistant in indexed text. Landing page extraction was limited. | Do not attribute screenshot naming to this domain. Calendar prioritization is optional future research, not core. |
| [Clevershot](https://clevershot.app/) | Separate Mac screenshot manager: content-aware local naming, organization, OCR library, cleanup and capture. | Explicit filename preview, undo journal, configurable folder rules, opt-in local models and confidence fallback for screenshots and arbitrary images. Feature by feature: [20-clevershot-research](20-clevershot-research.md). |
| [File Florist](https://fileflorist.com/) | Mac-only content-based file organization: analysis, proposed names, sorting, search, cleanup and recovery. On-device design; Apple Silicon macOS 26+, one-time paid license. | Free cross-platform Smart Files, typed rule previews, explicit scope, evidence-linked search, shared capture/media/download workflows and safe rollback. See [research and plan](16-smart-files.md). |
| [ClearShot by Whittled](https://whittled.dev/clearshot/) | Separate Mac capture/recording app; selection toolbar, OCR, pinning and URL actions. | Useful capture interaction reference; confirm intended vendor before claiming exact parity. |
| [Gradia](https://apps.gnome.org/Gradia/) / [repo](https://github.com/AlexanderVanhee/Gradia) | Linux screenshot beautification/annotation, import and screenshot workflow. | Non-destructive layers, styles/presets, capture-to-note and OCR integration, editable project format. |
| [CopyQ](https://copyq.readthedocs.io/en/latest/) | Persistent clipboard search, rich formats, commands and scripting; documented Wayland/GNOME limits. | Simple Win+V-like picker, secure retention, opt-in transforms; disclose unsupported background monitoring. |
| [Flameshot](https://flameshot.org/docs/overview/overview/) | Interactive region annotation, clipboard/save/share and CLI; Wayland support varies. | Smooth native capture editor, style presets, OCR index, explicit portal fallback. |
| [Espanso](https://espanso.org/) | Keyword-based text expansion with reusable templates and packages. | Shared snippets and explicit paste actions first; automatic expansion only when safe backend available. |
| [Kando](https://kando.menu/) | Radial menus, directional gestures, nested actions and macros. | Optional radial view of the same command registry, keyboard alternative and conflict detection. |
| [OBS Studio](https://github.com/obsproject/obs-studio) | Scene/source composition, capture, encoding, recording and streaming. | Simple recording controls and quick editor for demos; borrow device/encoder resilience, not full production studio. |
| [ShareX](https://getsharex.com/) | Capture, recording, GIF, OCR, image tools, configurable post-capture tasks and upload destinations. | Local-only default, unified job feedback, safe explicit external destinations. Main product Windows-oriented; site also lists macOS/Linux artifacts, maturity not tested. |
| [HandBrake](https://handbrake.fr/) | Open-source cross-platform video transcoding with codec/preset workflow. | Simple target-size/device presets, batch queue, inspect before export; advanced encoding still optional. |
| [Jellykit](https://www.jellykit.io/) | Browser-local utilities for image, PDF, media, text and code. Multiple similar domains exist; intended site not confirmed. | Native processing, larger-file streaming, offline job queues, integrated clipboard and files. |
| [UNFCK](https://unfck.site/) | 760 small browser tools for text, code, images, PDF, audio, video and maths; no uploads or accounts. | The same local tools natively, from the palette. Compared by category in [18-launcher-research](18-launcher-research.md#unfck-a-list-of-small-tools). |
| VideoSucks (videosucks.com) | User-described video downloader. Public site could not be retrieved in this research. | Local downloader with format choice, queue, subtitles, privacy and direct edit/convert. |
| [Conky](https://github.com/brndnmtthws/conky) | Configurable system monitoring display on Linux. | Visual widget builder and low-rate sampling shared with dashboard; compositor limits apply. |
| [Sticky Notes by johanan](https://github.com/johanan-23/gnome-sticky-notes) | Pastel desktop notes, optional all-workspace behavior, hidden from normal switcher/dock, unfocused notes tuck behind windows. | Notes + real files + searchable notebook with sticky projections, position restore where permitted. No promise of identical shell behavior. |
| [Kiwi (is not Apple)](https://extensions.gnome.org/extension/8276/kiwi-is-not-apple/) | GNOME shell customization including macOS-inspired controls, fullscreen workspace behavior, panel and dock effects, tiling and notification tweaks. | Premium Daylayer windows, independent launcher/favorites, open OS settings; shell styling remains out of scope without supported APIs. |
| [Vitals](https://extensions.gnome.org/extension/1460/vitals/) | Panel sensor monitoring. | Standalone resource dashboard, selectable widgets, histories and per-device availability, no panel injection. |
| [Dash to Dock](https://extensions.gnome.org/extension/307/dash-to-dock/) / [Dash to Panel](https://github.com/home-sweet-gnome/dash-to-panel) | Shell-managed launchers/task switching and panel placement. | Provide a standalone favorites shelf and native settings links; do not claim to replace the GNOME dock. |
| [Rectangle](https://rectangleapp.com/) | Keyboard and edge snapping; free core, paid Pro. | Discoverable layout presets, per-monitor rules and adapter-dependent restoration. |
| [AeroSpace](https://github.com/nikitabobko/AeroSpace) | i3-style macOS tiling, keyboard-driven workflows and configuration. | Declarative workspace presets, layout preview, no assumption of universal GNOME control. |
| [Moom](https://manytricks.com/moom/) | Custom window actions, grids and pop-up layout palette. | Visual layout designer and shared shortcut registry; avoid dependence on window decorations. |
| [Loop](https://github.com/MrKai77/Loop) | Mac window management with visual/radial interaction. | Radial layout picker, live preview if backend supports it, keyboard equivalents. |
| [BetterTouchTool](https://folivora.ai/) | Configurable input triggers (trackpad/mouse/keyboard), action chains and window tooling. | Permission-scoped trigger/action graph, local recipes and explicit fallbacks. |
| [Windows Notepad](https://blogs.windows.com/windows-insider/2023/08/31/new-updates-for-snipping-tool-and-notepad-for-windows-insiders/) | Tabs and restoration of unsaved session edits, without implicitly overwriting source files. | Fast plain-text workspace plus recovery, Markdown and explicit save semantics. |
| [Notion](https://www.notion.com/help/writing-and-editing-basics) | Rich structured writing and block editing. | Local notes with blocks, task lists and widget projection; no collaboration/database parity promised. |

## PowerToys inventory mapping

Based on the Microsoft utility index, all listed modules map to the roadmap:

| Upstream utility | Daylayer equivalent / decision |
|---|---|
| Advanced Paste | Clipboard transforms (CLP) |
| Always On Top | Window pin (WRK, conditional) |
| Awake | SYS inhibitor |
| Color Picker | CAP/SYS shared color history |
| Command Not Found | DEV optional package suggestion, no automatic installs |
| Command Palette, PowerToys Run | CMD palette |
| Crop And Lock | WRK pinned preview, read-only capture fallback |
| Environment Variables | DEV scoped profiles and export; never edit global silently |
| FancyZones | WRK layout designer |
| File Explorer add-ons, Peek | FIL preview in own file picker; no explorer injection |
| File Locksmith | FIL open-handle inspection where permitted |
| Grab And Move | WRK window operations, compositor dependent |
| Hosts File Editor | Deferred: system change requires explicit authorization; not P0 |
| Image Resizer | MED batch resize |
| Keyboard Manager, Shortcut Guide, Quick Accent | INP shortcut UI, accents, remapping where supported |
| Light Switch | SYS theme scheduling via supported settings |
| Mouse utilities | INP pointer locator, highlight, crosshair, jump/wrap conditional |
| Mouse Without Borders | Deferred network-control scope; no privileged listener by default |
| New+ | FIL user templates |
| Power Display | SYS monitor controls where supported (DDC/CI optional) |
| PowerRename | FIL bulk rename and journal |
| Registry Preview | Windows-only future; no Linux equivalent required |
| Screen Ruler | CAP pixel ruler; screenshot measurement fallback |
| Text Extractor | AI OCR |
| Window Hopper | WRK window search/switch conditional |
| Workspaces | WRK app groups and restoration |
| ZoomIt | CAP screenshot zoom/annotation; global overlay conditional |

## Strategic comparison

Do not try to beat OBS at streaming, Notion at collaboration or HandBrake at every encoding option. Aim to outperform the combined workflow cost of installing unrelated apps: one shortcut vocabulary, interoperable artifacts, predictable local permissions, undoable file operations, consistent exports and one jobs panel. Validate through usability tests instead of unsupported claims about speed or superiority.
