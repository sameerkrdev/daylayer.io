# WRK — Window and workspace manager

**Status:** Started as palette commands on GNOME with the optional companion (WRK-001, WRK-002, WRK-007, WRK-010, WRK-011, WRK-014, see [ADR 0009](../adr/0009-companion-windows-and-clipboard.md)); checked in a headless session, not by hand. No window of its own. **References:** FancyZones, PowerToys Workspaces, Rectangle, Moom, AeroSpace, Loop, Kiwi, [Raycast](https://www.raycast.com/core-features/window-management). See [competitors](../03-competitors.md) for source links.

Save app groups and layouts; automate window positioning only when supported.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| WRK-001 | P1 | App group presets |
| WRK-002 | P1 | launch multiple apps |
| WRK-003 | P1 | visual layout designer |
| WRK-004 | P1 | custom tiling zones |
| WRK-005 | P1 | drag-to-snap conditional |
| WRK-006 | P1 | keyboard-based movement/resize |
| WRK-007 | P1 | halves/thirds/quadrants |
| WRK-008 | P1 | per-monitor profiles |
| WRK-009 | P1 | switch workspaces |
| WRK-010 | P1 | move windows between monitors/workspaces |
| WRK-011 | P1 | always-on-top conditional |
| WRK-012 | P1 | focused-window highlight conditional |
| WRK-013 | P1 | window rules |
| WRK-014 | P1 | window search/switch |
| WRK-015 | P1 | manual restore instructions |
| WRK-016 | P1 | partial success reporting |
| WRK-017 | P2 | Automatic application placement |
| WRK-018 | P2 | saved layout restore |
| WRK-019 | P2 | dynamic tiling and reflow |
| WRK-020 | P2 | app-specific rules |
| WRK-021 | P2 | fullscreen-to-new-workspace |
| WRK-022 | P2 | monitor reconnect profiles |
| WRK-023 | P2 | window cycling |
| WRK-024 | P2 | cropped window preview |
| WRK-025 | P2 | radial layout selection |
| WRK-026 | P2 | conditional window pinning |
| WRK-027 | P2 | focus layout |

## User experience and implementation

Use capability adapter for window enumeration/control and compositor protocols; X11 EWMH where supported. GNOME Wayland no universal external window control, so P1 app launch group and layout guide are real deliverables even without placement. KDE/other compositor separate probes. Store normalized zone rects and display identity; handle monitor change, app startup timing, multi-instance matching and partial failure.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Create group and launch two apps, preview layout, restore only supported windows, show unavailable positioning controls on GNOME, never falsely report success, keyboard and multi-monitor tests.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
