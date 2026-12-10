# Design system and experience

Direction: premium desktop-native utility, calm like macOS, discoverable like Windows PowerToys, keyboard-efficient like Raycast. Do not copy proprietary brand assets or skin the entire GNOME shell. Design tokens below are proposals.

| Token | Light | Dark |
|---|---|---|
| Canvas | #F6F7F8 | #121417 |
| Surface | #FFFFFF | #1B1E23 |
| Elevated | #FFFFFF | #24282E |
| Text | #202329 | #F0F2F4 |
| Muted | #5C6570 | #AAB3BD |
| Border | #DCE0E4 | #353A43 |
| Accent | #3B6419 | #CBEA9A |
| Error | #B42318 | #FF9B91 |
| Focus | #356AC3 | #8EB9FF |

Accent (user choice in Settings, light/dark): blue #356AC3/#8EB9FF (the Focus token, default), green #2F7D32/#8FD694, teal #0F7B72/#7FDCCF, purple #6E46B8/#C4A7FF, pink #B83C7E/#FF9FCF, orange #B5531A/#FFB27A. Theme follows the system unless the user picks Light or Dark.

Pastel sticky notes: mint #D8EDE1, yellow #F6EDBF, blue #DCE8F8, rose #F3D8DB, lavender #E9DFF5 with dark text. Use system UI font or open-source Inter fallback; monospace system font for code. 4px spacing base; 8/12/16/24/32 padding; 8px controls, 12px cards, 16px transient surfaces. UI text 13–14px default with OS scale, title 20–28px, keyboard hints 11–12px. Use consistent Lucide-style line icons after license review. Verify contrast 4.5:1 normal text and keyboard focus. No glass dependence: blur is optional and platform-supported only; solid surfaces default.

## Surfaces / screen inventory

| Surface | Layout and interactions |
|---|---|
| First run | Welcome → capability scan → pick modules → shortcut configuration → optional permission actions. No account or upfront AI downloads. |
| Dashboard | Left nav (Home, Capture, Clipboard, Media, Workspace, Files, Notes, System, AI, Automation, Settings); right content with recently used commands, enabled modules, active jobs, permissions. Avoid turning it into giant decorative tile grid. |
| Palette | Compact ~640 logical px width, centered by OS where possible, search field, grouped results, icons, keyboard labels, secondary actions, inline calc/preview; Esc dismiss, Enter executes, arrows move selection. |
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

120–180ms for palette/menus, 180–240ms panels, reduced-motion mode removes transforms; avoid animating heavy image/video buffers. Use native focus, IME, clipboard, drag/drop, file chooser, multi-monitor scale. 60fps interaction target; never block GUI thread on IO. Optimistic only for reversible actions; show progress/cancel and recovery on failure. Restore focus where platform allows. Do not use global overlays to mimic OS behavior when not supported.

## Accessibility

Full keyboard navigation, predictable tab order, accessible names/roles/values, screen reader tests (Orca; other OS later), visible focus, text scaling, high contrast, non-color-only errors, reduced motion, caption editing, accessible shortcuts and alternative pointer actions. RTL and localization from first UI strings. Test with 100/125/150/200% scaling and multiple displays. Use notification alternatives when tray absent.

## Smart Files interface

Three-pane native file workspace: sidebar (folders, review, rules, cleanup, history), center virtualized file table with original/proposed names, destination and status, right evidence/preview panel. Batch action bar: analyze, rename only, sort, approve selected, undo. Show pending and applied states distinctly, never optimistic success for disk operations. Keyboard: arrows, Space preview, Enter open, Esc cancel; explicit approval for mutation. Quiet progress with counts and errors, optional notifications without sensitive filenames, accessible confidence text, light/dark and reduced motion. A sample-files tour demonstrates changes before folder access. See [Smart Files](16-smart-files.md).
