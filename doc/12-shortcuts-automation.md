# Shortcut, gesture and automation system

One action registry, multiple trigger types. Default suggestions below are not globally reserved and must be checked against existing OS bindings. On GNOME, offer guided OS shortcut creation invoking `daylayer run <action-id>` (or `daylayer toggle` for the palette) when the GlobalShortcuts portal is unavailable.

| Action | Suggested shortcut |
|---|---|
| Palette | Super+Space (may conflict with input switching; choose alternative) |
| Clipboard | Super+V (may conflict with GNOME notifications) |
| Region capture | Super+Shift+S |
| OCR | Super+Shift+T |
| Recording | Super+Shift+R |
| Quick note | Super+Shift+N |
| Color picker | Super+Shift+C |
| Workspace picker | Super+Shift+W |
| Stop capture | Configurable, always show UI stop |

Shortcut record UI: capture chord in focused control, normalize modifiers, detect duplicate app binding and OS registration errors, display scope and provider; allow disable/reset, export/import; support international keyboard layouts and IME. No keyboard hook to collect unrelated text. Global multi-key sequences/remapping only when platform exposes safe supported APIs; P0 explicit palette snippets.

Gesture system: in-app pinch/zoom, scroll, swipe between views, drag/drop, optional radial menu; global trackpad swipes, mouse button chains, hot corners and pointer jumps conditional. Show live local test pad, sensitivity, direction, threshold, cancel zone and keyboard alternative. No overriding compositor navigation without consent.

Automation schema: recipe ID, title, trigger (manual/shortcut/scheduled/approved folder event), condition predicates, typed command steps, explicit data mappings, permissions, max run time, concurrency, error policy, user confirmation rules. Actions reuse registry and emit jobs/events. Scheduled tasks disabled by default; watch only selected folders; debounce and exclude own output to avoid loops. Destructive actions require confirmation; no remote control or unrestricted AI shell execution. Advanced scripts use explicit user-owned executable with fixed args and separate confirmation; plugin sandbox is a future project. Export recipes as human-readable JSON with version; secrets are references, never inline.

## Smart Files commands

Register `files.scan`, `files.previewPlan`, `files.rename`, `files.sort`, `files.undo`, `files.search`, `files.ask`, `files.cleanupReview`, `files.pauseWatch`. Use the existing configurable palette and shortcuts; no mandatory global binding. Mutation commands accept a reviewed plan ID and revalidate at commit. Watch rules compile into typed predicates with bounded roots, schedules, action limits and an explicit consent version; no free-form shell/model execution.
