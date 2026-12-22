# SYS — System utilities, resource monitor and dock/favorites

**Status:** Started as palette commands: keep awake, colour picker, settings pages, ports, programs, sound devices, focus time (SYS-001 to SYS-003, SYS-008 to SYS-011, SYS-016 in part). Added on 2026-12-22, **not tested by hand**: SYS-030 to SYS-039. SYS-036 to SYS-039 need the companion as changed on 2026-12-22, which GNOME loads only after logging out and in. **More references:** Raycast [system](https://www.raycast.com/core-features/system) and [focus](https://www.raycast.com/core-features/focus). **References:** PowerToys Awake/Color Picker/Screen Ruler/ZoomIt/Power Display, Vitals, Conky, Kiwi, Dash to Dock. See [competitors](../03-competitors.md) for source links.

Convenient system information and small desktop actions.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| SYS-001 | P0 | Awake with timed/until-disabled inhibitor |
| SYS-002 | P0 | color picker via portal or screenshot |
| SYS-003 | P0 | system settings shortcuts |
| SYS-004 | P0 | module enable/disable |
| SYS-005 | P0 | CPU/RAM summary |
| SYS-006 | P1 | CPU per-core/load, GPU utilization/VRAM/temperature where supported, RAM/swap, disk capacity/IO, network traffic, battery/temperature/fans |
| SYS-007 | P1 | history |
| SYS-008 | P1 | process manager |
| SYS-009 | P1 | port manager |
| SYS-010 | P1 | identify/terminate owned process with confirmation |
| SYS-011 | P1 | audio device switch |
| SYS-012 | P1 | screen ruler inside capture |
| SYS-013 | P1 | ZoomIt-style zoom in editor |
| SYS-014 | P1 | favorites shelf/launcher |
| SYS-015 | P1 | dock manager links to supported OS settings |
| SYS-016 | P1 | focus mode |
| SYS-017 | P1 | app manager links |
| SYS-018 | P1 | quick settings |
| SYS-019 | P1 | clock |
| SYS-020 | P1 | theme scheduling via supported APIs |
| SYS-021 | P2 | External monitor brightness/DDC where safe |
| SYS-022 | P2 | per-app resource alerts |
| SYS-023 | P2 | panel-style floating widgets where supported |
| SYS-024 | P2 | global screen zoom/overlay conditional |
| SYS-025 | P2 | pointer utilities shared INP |
| SYS-026 | P2 | native dock customization only supported APIs |
| SYS-027 | P2 | no GNOME panel/dock injection |
| SYS-028 | P2 | environment profiles |
| SYS-029 | P2 | host file viewer read-only initially |
| SYS-030 | P1 | Set the volume to 0, 25, 50, 75 or 100 %, or to a typed number |
| SYS-031 | P1 | Turn the camera off or on through GNOME's privacy setting (`disable-camera`); apps that ask through the camera portal are refused, apps that open the device themselves are not |
| SYS-032 | P1 | Airplane mode on or off through GNOME's own rfkill service |
| SYS-033 | P1 | Hibernate, where the system allows it |
| SYS-034 | P1 | Eject one removable drive or all of them |
| SYS-035 | P1 | Show or hide hidden files in the file manager (GTK 4 file chooser setting) |
| SYS-036 | P1 | Focus time blocks chosen apps: quits them when it starts and whenever they start (companion), and the palette does not start them; any length up to 24 hours |
| SYS-037 | P1 | Show the desktop: minimise every window on the workspace (companion) |
| SYS-038 | P1 | Dismiss all notifications, as GNOME's Clear button does (companion) |
| SYS-039 | P1 | Quit all apps, or all but the one in front, asking first (companion) |

## User experience and implementation

procfs/sysfs and OS APIs; optional dynamic NVML for NVIDIA, no required vendor driver. Sample only when needed with interval floor and graph ring buffers. Inhibit portal or supported system session API, release on stop/exit. Local process/port inspection within user privileges. Native shelf is own window, not shell dock. Settings write only supported public APIs, never silent privilege escalation.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Idle sampling rate configurable; missing sensors show unavailable not zero; timed awake releases; process kill requires target confirmation; tray absent fallback; test suspend, lock and GPU-less machine; color picker fallback works.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
