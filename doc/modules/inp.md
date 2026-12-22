# INP — Keyboard, mouse, gestures and shortcuts

**Status:** INP-009 to INP-011 (mouse tools through the companion, [ADR 0042](../adr/0042-mouse-tools-in-the-companion.md)) were built on 2026-12-22 and tried with a made-up mouse. INP-100 to INP-108 (touchpad gestures through the companion, [ADR 0038](../adr/0038-touchpad-gestures.md)) and INP-120 to INP-125 (shortcuts of two steps, [ADR 0014](../adr/0014-shortcuts-through-the-companion.md)) were written on 2026-12-22. How events become gestures and how a second step is found is tested with Node. Two steps were run in a private headless GNOME 50 on 2026-12-22: the right key, a key with Ctrl, a wrong key, Esc, a click and the end of the time. Gestures were only turned on and off there; they were not tried on a touchpad. Nothing was tried by hand. Hot corners (INP-019) are WRK-115. Before that: In progress (2026-12-20): global keys for Daylayer's own shortcuts and for commands are set in Daylayer (INP-001, INP-005). With the GNOME companion on, it takes them and reports keys that something else uses (INP-002); without it, the GlobalShortcuts portal (INP-007) ([ADR 0014](../adr/0014-shortcuts-through-the-companion.md)). Not tested by hand. **References:** PowerToys Keyboard Manager/Mouse Utilities, Kando, BetterTouchTool, Espanso. See [competitors](../03-competitors.md) for source links.

Consistent action binding and interaction across modules.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| INP-001 | P0 | Shared shortcut registry |
| INP-002 | P0 | conflict detection |
| INP-003 | P0 | scope and capability labels |
| INP-004 | P0 | keyboard guide |
| INP-005 | P0 | custom per-command shortcut |
| INP-006 | P0 | in-app keyboard navigation |
| INP-007 | P0 | manual OS setup fallback |
| INP-008 | P1 | Radial menu with nested actions |
| INP-009 | P1 | mouse spotlight/find my mouse conditional |
| INP-010 | P1 | pointer crosshair |
| INP-011 | P1 | cursor highlight |
| INP-012 | P1 | in-app gesture controls |
| INP-013 | P1 | gesture test pad |
| INP-014 | P1 | quick accent/emoji |
| INP-015 | P1 | remap shortcuts where supported |
| INP-016 | P1 | multi-action bindings |
| INP-017 | P1 | shortcut import/export |
| INP-018 | P2 | Global trackpad gestures |
| INP-019 | P2 | global mouse buttons and hot corners |
| INP-020 | P2 | key remap and key sequences |
| INP-021 | P2 | text expansion |
| INP-022 | P2 | cursor wrap/jump/autohide/button lock |
| INP-023 | P2 | macro sequences |
| INP-024 | P2 | keyboard visualization |
| INP-025 | P2 | all global actions conditional |
| INP-026 | P2 | no persistent root hook |
| INP-100 | P1 | Swipes with three and four fingers, each direction with an action of its own |
| INP-101 | P1 | Pinching and spreading with three and four fingers |
| INP-102 | P2 | Resting three or four fingers, shortly or longer |
| INP-103 | P1 | Desktops, windows, the overview, volume and brightness follow the fingers |
| INP-104 | P1 | Swipe down, wait, then to a side: the window takes that half |
| INP-105 | P1 | Any command of Daylayer for a gesture |
| INP-106 | P2 | Speed of the gestures |
| INP-107 | P1 | GNOME's own gestures until the user changes one, and a way back to them |
| INP-108 | P1 | A picture of the hand for each gesture in the settings |
| INP-120 | P1 | Shortcuts of two steps, one after the other, for all of Daylayer's shortcuts |
| INP-121 | P1 | A recorder for a single key, keys together, or two steps; it says why a key is refused |
| INP-122 | P1 | After the first step, a sheet with the possible second ones, for a time the user sets |
| INP-123 | P1 | Clashes named: Daylayer's own keys, first steps, and GNOME's keys |
| INP-124 | P2 | Search in a feature's commands, and back to the first keys |
| INP-125 | P1 | Commands for everything the mouse does with windows, layouts and desktops, for keys and gestures alike |

## User experience and implementation

Use portal GlobalShortcuts if backend supports and native OS mechanisms with consent. No global input logging, no unrestricted /dev/input, no persistent privileged service. In-app QML input handlers for gestures; radial action registry; test mode and reduced motion.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Bind action, detect conflict, unbind, invoke action in supported mode; show manual setup when unavailable; no event capture while not in test/binding flow except explicit approved backend; all pointer features have keyboard equivalents.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
