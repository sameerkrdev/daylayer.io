# Design system and experience

Direction: premium desktop-native utility, calm like macOS, discoverable like Windows PowerToys, keyboard-efficient like Raycast. Do not copy proprietary brand assets or skin the entire GNOME shell.

The look is **macOS-like** (user decided 2026-12-22, replacing Daybreak of 2026-12-11): neutral greys, cards without borders, soft corners, the accent used sparingly, macOS switches and segmented tabs. The values live in [ui/tokens/Tokens.qml](../ui/tokens/Tokens.qml).

| Token | Light | Dark | Use |
|---|---|---|---|
| Canvas | #F3F3F4 | #121212 | The window behind cards, text boxes |
| Side | #FAFAFA | #1B1B1B | Navigation |
| Surface | #FFFFFF | #1A1A1A | Cards, toolbars, palette |
| Elevated | #F4F4F4 | #252525 | Under the mouse |
| Selected | #E3E3E5 | #303030 | The chosen row or tool |
| Fill | #E5E5E5 | #2E2E2E | Tracks of switches and tabs |
| Chip | #FFFFFF | #5A5A5A | The chosen tab on its track |
| Text | #1D1D1F | #FFFFFF | |
| Muted | #606060 | #A5A5A5 | |
| Border | #E0E0E0 | #383838 | Hairlines |
| Error | #B42318 | #FF7A75 | |

Themes (CMD-084 to CMD-086) replace these colours, and `accent`, `accentFill` and `onAccent`, for the light or the dark look. A theme may also set `surfaceEnd`, the lower end of the palette's background (CMD-148); without it the palette has the one colour `surface`. The table is the default and does not change with them (`tests/unit/test_theme.cpp` checks it). Built-in themes of our own, in `app/qml/ThemeCatalog.qml`, all with text at 4.5:1 or more: Paper, Harbour and Ink (light); Night harbour, Moss, Ember and Blackout (dark). Ink and Blackout are for high contrast. The interface size (General: 1, 1.15 or 1.3) multiplies text, padding and the palette; toolbars keep their size.

Accent (user choice in Settings; light text, dark text, fill under white): orange #B04A08/#FFB866/#C2510A (default, the logo's sunrise), blue #0A5BC4/#7DB4FF/#0064D2, green #2F7D32/#8FD694/#2E7D32, teal #0F7B72/#7FDCCF/#00796B, purple #6E46B8/#C4A7FF/#6E46B8, pink #B83C7E/#FF9FCF/#B83C7E. It marks focus, sidebar icons, switches that are on and main buttons. Checked 2026-12-22: text and muted text at least 4.8:1 on every surface above, white on every fill at least 4.6:1, accents at least 3.9:1 as icons. Theme follows the system unless the user picks Light or Dark. Rendering is in software ([ADR 0006](adr/0006-software-rendering.md)), so shadows are drawn as soft edges and there is no blur.

Logo: [data/icons/io.daylayer.Daylayer.svg](../data/icons/io.daylayer.Daylayer.svg) is the app icon; `Logo.qml` draws the same shapes in the app, also in one colour. Do not recolour or stretch it.

Pastel sticky notes: mint #D8EDE1, yellow #F6EDBF, blue #DCE8F8, rose #F3D8DB, lavender #E9DFF5 with dark text. The interface font is Figtree, built into the app, with the system font for letters it lacks; monospace system font for code. 4px spacing base; 8/12/16/24/32 padding; 8px controls, 12px cards, 16px transient surfaces. UI text 16px (12 pt) with OS scale, titles 28px, hints 14px. Use consistent Lucide-style line icons after license review. Verify contrast 4.5:1 normal text and keyboard focus. No glass dependence: blur is optional and platform-supported only; solid surfaces default.

## Surfaces / screen inventory

| Surface | Layout and interactions |
|---|---|
| First run | The welcome tour over the settings window: six steps (welcome, the palette keys, Ctrl+K, features, shortcuts, privacy), Skip, Back and Next, then Open the palette. Reopened from About. Preferences.tourSeen marks it seen (user decided 2026-12-22). |
| Home and settings | One window (user decided 2027-01-01, from a preview). At the left Home, General, Look and feel and Shortcuts, then the features in groups that open, dimmed while off, and the search of the settings at the foot. Home: one search over all tools, four things to go on with, ten apps as tiles in up to five columns, and twelve quick tools, or all features. General opens Launcher, Keyboard, Backup and network, and About. A feature page holds everything about it: switch, pictures, how to use it with Try it buttons that type an example into the palette, good to know, its keys and its settings. |
| Feature tiles | Each feature has a tile colour (ExtensionCatalog `tint`): a white line icon on a rounded square, in the sidebar (22 px), on Home (42 and 24 px) and on its page (54 px). General is grey; Home, Look and feel and Shortcuts have a colour of their own. As macOS and Raycast settings (references looked at 2026-12-22). |
| Palette window | 750 px wide, radius 26 (`paletteRadius`; pills and panels 18, the chosen row 10), a 64 px search bar with no line under it, 38 px rows with outlined shortcut caps. Icons and headings start at 16, the typed text and titles at 50. A preview takes 62% beside the list, with its facts as label and value rows. |
| Palette foot | Two floating pills, as Raycast 2: on the left a short message, the tip or where you are; on the right what Enter does with a ↵ cap, then Actions, quieter, with Ctrl K caps. The actions panel opens over that pill. |
| Confirming | What cannot be undone asks in a card over the dimmed palette: Enter confirms, Esc cancels. |
| Palette tips | One tip at the foot of the empty palette per opening, each shown once (Preferences.paletteTip), off under General. A tip with an example types it in when clicked. |
| Palette | Centered by OS where possible, search field, grouped results, icons, keyboard labels, secondary actions, inline calc/preview; Esc dismiss, Enter executes, arrows move selection. |
| Clipboard | Search, filters, text/image previews, pin, expiry, copy and transform; visible Pause History and current capability. |
| Capture | Portal or supported region capture → minimal toolbar (region/window/full/OCR/record). Quick preview with copy/save/edit/pin; when floating unavailable show normal window. |
| Screenshot editor | Left toolbar, central zoomable canvas, right properties, bottom status; non-destructive layers; export preview and redaction warning. |
| Library | Grid/list, tags, date, OCR search, filenames, batch rename and undo, delete-to-trash confirmation. |
| Recorder | Source selector, mic/system audio toggles, quality and timer, visible stop/pause; mini HUD when allowed; persistent recording indicator. |
| Video editor | Preview, timeline, tracks (video/audio/captions), trim handles, properties, export sheet; proxies optional. |
| Media toolbox | Searchable action list, drag/drop queue, per-item parameters, compare output estimate, export location, cancel/retry. |
| Downloads | Paste URL, analyze source, quality/audio/subtitle choice, destination, explicit start, progress, errors, completed history. |
| Workspace | Monitor layout preview, app groups, rules, keyboard bindings, capability indicator; unsupported geometry controls disabled with explanation. |
| Files | User-selected folders, preview, rename rules, before/after diff, conflicts, confirm, undo. |
| Notes | Tabs + tree/list, editor, Markdown/plain/block modes, command menu, checklists, backlinks later, autosave/session recovery; sticky note projection. |
| Sticky widgets | Resizable pastel note windows, drag handle, edit, minimize/hide, pin where permitted; dashboard board fallback. |
| System monitor | CPU/RAM/GPU/network/disk panels, processes, sensors, chart history, sample rate and pause controls. |
| Shortcuts/gestures | Search actions, record binding, detect collision, scope, reset; optional radial menu and test area. |
| AI model manager | Capability, model name/version/license, size, RAM estimate, download/verify/delete, offline state; no auto-network. |
| Settings | Modules, appearance, shortcut registry, data retention, privacy, permissions, integrations, updates, logs, accessibility. |

## Motion and responsiveness

The maintainer asked on 2027-01-01 that all of Daylayer feels like a Mac. The pieces for it are shared, so that every window moves alike: `Tokens.quick` (130 ms, colours and what fades) and `Tokens.smooth` (260 ms, what moves), both 0 while GNOME's animations are off; `Fade` and `Glide` for a Behavior; `Arrive` for menus, dialogs, tooltips and pages; `Shadow` under what floats; `Halo` around a text box with the keyboard; `ScrollThumb` for lists and pages. Nothing waits for an animation: what arrives takes clicks and keys at once, and what closes goes at once.

Reduced-motion mode removes transforms; avoid animating heavy image/video buffers. Use native focus, IME, clipboard, drag/drop, file chooser, multi-monitor scale. 60fps interaction target; never block GUI thread on IO. Optimistic only for reversible actions; show progress/cancel and recovery on failure. Restore focus where platform allows. Do not use global overlays to mimic OS behavior when not supported.

## Accessibility

Full keyboard navigation, predictable tab order, accessible names/roles/values, screen reader tests (Orca; other OS later), visible focus, text scaling, high contrast, non-color-only errors, reduced motion, caption editing, accessible shortcuts and alternative pointer actions. RTL and localization from first UI strings. Test with 100/125/150/200% scaling and multiple displays. Use notification alternatives when tray absent.

## Smart Files interface

Three-pane native file workspace: sidebar (folders, review, rules, cleanup, history), center virtualized file table with original/proposed names, destination and status, right evidence/preview panel. Batch action bar: analyze, rename only, sort, approve selected, undo. Show pending and applied states distinctly, never optimistic success for disk operations. Keyboard: arrows, Space preview, Enter open, Esc cancel; explicit approval for mutation. Quiet progress with counts and errors, optional notifications without sensitive filenames, accessible confidence text, light/dark and reduced motion. A sample-files tour demonstrates changes before folder access. See [Smart Files](16-smart-files.md).
