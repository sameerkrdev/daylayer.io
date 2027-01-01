# SYS — System utilities, resource monitor and dock/favorites

**Status:** On 2026-12-28 each state got one "Toggle" command, and the old command names still work; not tested by hand. SYS-128, notices for what goes on or off, and icons for the monitor's numbers in the top bar were written on 2027-01-01. SYS-110 to SYS-127 were written on 2026-12-22 ([ADR 0040](../adr/0040-customising-the-desktop.md)); not tested by hand. They cover SYS-015, SYS-020 and SYS-026. SYS-117 to SYS-122 and parts of SYS-123 and SYS-125 need the companion. SYS-080 was built on 2026-12-22: unit tests pass, not tested by hand. SYS-070 to SYS-072 were written on 2026-12-22 and are not tested by hand; the files of Lutris, Heroic and Bottles were not tried with the real programs. Started as palette commands: keep awake, colour picker, settings pages, ports, programs, sound devices, focus time (SYS-001 to SYS-003, SYS-008 to SYS-011, SYS-016 in part). Added on 2026-12-22, **not tested by hand**: SYS-030 to SYS-039 and SYS-050 to SYS-064. SYS-036 to SYS-039, SYS-053, SYS-055, SYS-057, SYS-058 and SYS-062 need the companion as changed on 2026-12-22, which GNOME loads only after logging out and in. **More references:** Raycast [system](https://www.raycast.com/core-features/system) and [focus](https://www.raycast.com/core-features/focus). **References:** PowerToys Awake/Color Picker/Screen Ruler/ZoomIt/Power Display, Vitals, Conky, Kiwi, Dash to Dock. See [competitors](../03-competitors.md) for source links.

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
| SYS-050 | P1 | Focus time: pause (with a reminder after 5 to 30 minutes), go on, add minutes, finish; the last session again with one command. Its clock stands still while the computer sleeps |
| SYS-051 | P1 | Focus time takes a goal, no end (it stops after 24 hours), and typed lengths: `50 write`, `1h 30m`, `until 16:30` |
| SYS-052 | P1 | Categories of apps: @social, @email, @games, @media, @news, @browsers, found by what the apps say they are, and the user's own |
| SYS-053 | P1 | Allow-only mode: every app is blocked but the chosen ones, Daylayer, Files and GNOME Settings |
| SYS-054 | P1 | Rounds and breaks, `4x25/5`. Notifications and apps are free in the breaks (NOT-030) |
| SYS-055 | P1 | Snooze one blocked app for some minutes, from the bar, the palette or the app's actions; can be turned off |
| SYS-056 | P1 | A small floating bar with the goal, the time, pause, five minutes more and finish. It is a process of its own while it shows, as the recording toolbar ([ADR 0008](../adr/0008-recording-toolbar-x11.md)) |
| SYS-057 | P1 | Start the apps again that focus time quit (setting, off at first) |
| SYS-058 | P1 | Quit unused apps: asks chosen apps to close after some minutes without the keyboard. Never an app that plays or records (`pw-dump`; without it, or when a sound cannot be told to an app, nothing is quit), that has a dialog open, or whose title marks unsaved work. Never kills |
| SYS-059 | P1 | Caps Lock as the Hyper key through GNOME's own `xkb-options` (`caps:hyper`), on the user's switch, and back to the options from before. Shortcuts can use Hyper |
| SYS-060 | P1 | Volume of each app that plays: louder, quieter, a number up to 100, mute (`wpctl`) |
| SYS-061 | P1 | Dark mode by the clock, while Daylayer runs. A choice made by hand stays until the next change |
| SYS-062 | P1 | Daylayer's keys rest while an app fills the screen (setting, off at first) |
| SYS-063 | P1 | My year with Daylayer: how often the palette, apps, commands and focus time were used. Counts only, in one private file, off at first, with a clear button; copied as text |
| SYS-064 | P1 | Games page: apps of the Game category and Steam's installed games |
| SYS-070 | P1 | Start focus time with a time and a goal, from the palette or `daylayer run focus.start` |
| SYS-071 | P2 | My year as a picture, copied or saved |
| SYS-072 | P2 | Games of Lutris, Heroic and Bottles |
| SYS-090 | P1 | Resource monitor: a window of its own with an overview. Covers SYS-005 |
| SYS-091 | P1 | Processor: all cores together and each one, their speed, load averages, temperature. SYS-091 to SYS-096 cover SYS-006 |
| SYS-092 | P1 | Memory: in use, kept files, swap, and the time programs wait for it (`/proc/pressure`) |
| SYS-093 | P1 | Graphics: what amdgpu and i915 write in `/sys`, and `nvidia-smi` where it is installed. A card that sleeps is not woken |
| SYS-094 | P1 | Disks: free space, and reads and writes of each |
| SYS-095 | P1 | Network: each connection with its rates and addresses |
| SYS-096 | P1 | Battery with power and health, temperature sensors and fans |
| SYS-097 | P1 | Processes: search, sort, as a list, by app or as a tree; own ones at first |
| SYS-098 | P1 | A process: details, open its folder, End and Force to end after a question, own ones only (the code of SYS-010) |
| SYS-099 | P1 | Graphs of the last 1, 5 and 60 minutes, in memory only. Covers SYS-007. Nothing is recorded while nobody looks, so there are gaps |
| SYS-103 | P2 | Processor, memory, temperature and network in GNOME's top bar, each with its own switch, off at first; through the companion |
| SYS-104 | P2 | A notification when a chosen limit is passed for a minute, off at first. For the computer, not for each app, so SYS-022 is only partly there |
| SYS-105 | P2 | Another extension with such numbers is named, and turned off only by a button |
| SYS-080 | P1 | Diagnostics page: versions, session, portals, companion and optional programs, copied without private data |
| SYS-110 | P1 | Customise window with a live drawing of the desktop, Undo, and "Put everything back" |
| SYS-111 | P1 | Looks: six of Daylayer's own; saving, deleting, exporting and importing (checked JSON) |
| SYS-112 | P1 | Mode, accent colour and high contrast; Daylayer's own accent and mode go along |
| SYS-113 | P1 | Dark mode from sunset to sunrise at a place the user types, or the city of the time zone; worked out here |
| SYS-114 | P1 | Night Light: on, warmth, times |
| SYS-115 | P1 | Wallpaper for light and dark, fit, slideshow of a folder, plain colours and gradients, accent suggested from the picture |
| SYS-116 | P1 | Dock settings of Ubuntu Dock and Dash to Dock: side, shape, size, hiding, opacity, signs, click, screens, bin, drives, apps button |
| SYS-117 | P1 | Dock: corners, room to the edge and blur (companion) |
| SYS-118 | P2 | Dock icons that grow under the pointer (companion) |
| SYS-119 | P1 | Top bar: opacity, blur, floating, height (companion) |
| SYS-120 | P1 | Clock: place (companion), hours, weekday, date, seconds; battery in percent; hiding Activities (companion) |
| SYS-121 | P2 | Top bar that hides by itself (companion) |
| SYS-122 | P1 | Blur of the overview, app folders, quick settings, calendar and notifications; strength, tint, off on battery (companion) |
| SYS-123 | P1 | Installed icon, pointer, GTK, shell (companion) and sound themes; pointer size |
| SYS-124 | P1 | Fonts for interface, documents, fixed width and title bars; size, scaling, hinting, smoothing |
| SYS-125 | P1 | Title bar buttons and their side, double click, focus, new windows in the middle, animations on, off or faster (companion) |
| SYS-126 | P2 | Desktop icons (Desktop Icons NG and its GTK 4 version): size, corner, home, bin, drives |
| SYS-127 | P2 | Event sounds, and links to GNOME's pages for mouse, sound and screens |
| SYS-128 | P1 | Order of everything in the top bar, also the items of other extensions ([ADR 0049](../adr/0049-moving-the-top-bars-items.md)) |

## Customising the desktop

What GNOME or a dock has a setting for is changed there with `gsettings`. The companion does the rest while Daylayer runs. See [ADR 0040](../adr/0040-customising-the-desktop.md).

Left out, and why:

| Not built | Why |
|---|---|
| Free order of the top bar's icons | They belong to other extensions, which put them back themselves |
| Rounded corners of windows | Each window would need its own shader, which costs power all the time and does not fit windows that draw their own shadow |
| Importing theme archives | Unpacking files from strangers needs its own checks. The window says where to put a theme |
| Pictures of GTK and pointer themes | GTK themes need GTK to draw them, and pointer files have a format of their own. The names are listed |
| Another picture on the lock screen | GNOME shows the wallpaper there and has no setting |
| Settings for GNOME's own dash | It has none |

Workspaces in the overview, hot corners and tiling are part of the Windows feature.

## The monitor

It was written on 2026-12-22 ([ADR 0039](../adr/0039-widgets-on-the-desktop.md)). It has not been compiled or tested by hand; the parsers have unit tests (`tests/unit/test_monitor.cpp`) that have not been run.

- **Where it reads.** Only `/proc` and `/sys`, without root. `core/system/proc.cpp` takes the texts apart, `app/monitor/` reads the files.
- **When it reads.** Every second with its window in front, every two seconds with it behind, every three seconds for the top bar, every ten seconds for a limit. With none of these there is no timer. A window that is not in sight reads nothing.
- **What it does not know.** Fans and temperatures that the kernel has no driver for. The use of Intel graphics cards, which the kernel tells only to administrators. Hidden processes on systems with `hidepid`.
- **Ending a process.** The process is checked by its number and its start time just before the signal, so a number that was given to another program meanwhile is never ended.

## What focus time does not do

It does not block websites by itself. Without root, a proxy or a hidden hook there is no way: `/etc/hosts` and browser policies need root, a proxy would read all traffic, and GNOME does not tell which page a browser shows. Daylayer's browser extension does it (CMD-183, [ADR 0035](../adr/0035-browser-extension.md)); it does not cover private windows. Without it, block the browser as an app (`@browsers`).

## User experience and implementation

procfs/sysfs and OS APIs; optional dynamic NVML for NVIDIA, no required vendor driver. Sample only when needed with interval floor and graph ring buffers. Inhibit portal or supported system session API, release on stop/exit. Local process/port inspection within user privileges. Native shelf is own window, not shell dock. Settings write only supported public APIs, never silent privilege escalation.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Idle sampling rate configurable; missing sensors show unavailable not zero; timed awake releases; process kill requires target confirmation; tray absent fallback; test suspend, lock and GPU-less machine; color picker fallback works.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
