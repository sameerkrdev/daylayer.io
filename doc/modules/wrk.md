# WRK — Window and workspace manager

**Status:** On 2026-12-28 the Windows settings got a screen gap, cycling, and dialogs for own commands and sets of apps; in a private GNOME an own command was saved and found in the palette; running it and saving a set of apps were not tested. WRK-100 to WRK-118 ([ADR 0037](../adr/0037-desktops-in-the-companion.md)) were written on 2026-12-22. Run in a private headless GNOME 50 on 2026-12-22: the choices at all four sides, the screen's edge, Ctrl, the picture of what goes in the free place, the menu of the title bar and the icon in the top bar, and small desktops at the left of the overview. Not run: automatic tiling with these, hot corners, the layout editor. Nothing was tried by hand. WRK-090 and WRK-091 were built on 2026-12-22: the free grid (mouse, arrow keys, Esc) and `window.set` on two screens were run in a private headless GNOME 50, not by hand. Started as palette commands on GNOME with the optional companion (WRK-001, WRK-002, WRK-007, WRK-010, WRK-011, WRK-014, see [ADR 0009](../adr/0009-companion-windows-and-clipboard.md)); checked in a headless session, not by hand. On 2026-12-22 WRK-009 (switch to the next or previous workspace) and WRK-038 to WRK-045 were added: Daylayer works out each place itself (`core/window/tiling.cpp`, unit tested) and the companion only moves the window. They need the companion as changed on 2026-12-22, which GNOME loads only after logging out and in, so they are **not tested by hand** or live. Also added on 2026-12-22: WRK-050 to WRK-059 (own window commands, layouts of several apps, windows of the same app, key presets). Their logic is unit tested (`core/window/layout.cpp`) and a private headless GNOME 50 session ran a layout of two apps on two screens and an own command as they should; **not tested by hand**. Built on 2026-12-22 as well ([ADR 0028](../adr/0028-tiling-in-the-companion.md)): layouts and their editor, snapping while dragging, the picker, workspaces with a start panel, and the rest of WRK-070 to WRK-087, with WRK-003 to WRK-006, WRK-008, WRK-012, WRK-013, WRK-017, WRK-019, WRK-022, and the first step of WRK-028 to WRK-030. The companion's part ran with a virtual mouse and keyboard in a private headless GNOME 50.1; the new windows were rendered offscreen with stand-in data. On 2026-12-22 the app and the companion also ran together in a private headless GNOME 50 with a virtual mouse: window commands, snapping to the left edge, the earlier size on dragging away, Ctrl and a place, "What goes here?", the layout editor opening, and three windows tiled automatically. **Nothing was tested by hand or on a real screen.** All of it is off until the user turns it on. **References:** FancyZones, PowerToys Workspaces, Rectangle, Moom, AeroSpace, Loop, Kiwi, [Raycast](https://www.raycast.com/core-features/window-management). See [competitors](../03-competitors.md) for source links.

Save app groups and layouts; automate window positioning only when supported. Save the session before logout and bring it back after login ([ADR 0016](../adr/0016-session-save-and-restore.md)).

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
| WRK-028 | P1 | Session save: apps, windows, workspaces, monitors, sizes and states, before logout and shutdown and every few minutes, opt-in ([ADR 0016](../adr/0016-session-save-and-restore.md)) |
| WRK-029 | P1 | Session restore: start the saved apps, match each new window to the saved one, move it into place (companion); without the companion, start the apps only |
| WRK-030 | P1 | Restore triggers: notification at login (first choice), automatic, palette command, `daylayer restore`, a `.desktop` file |
| WRK-031 | P1 | Session privacy: private folder, private browser windows never saved, apps never to save, saved commands never run by themselves |
| WRK-032 | P1 | Browser helper: start the browser with its own last-session restore |
| WRK-033 | P1 | Terminal helper: reopen terminals in their folders; list the commands that ran, each started with one press |
| WRK-034 | P1 | Code editor helper: reopen projects in VS Code, Cursor, Zed and others |
| WRK-035 | P2 | Document helper: reopen the files that viewers and editors had open, from their command lines |
| WRK-036 | P2 | Files helper: reopen the folders that file manager windows showed |
| WRK-037 | P1 | Named sessions: save the current session under a name and open it any time; they are the app groups of WRK-001 |
| WRK-038 | P1 | Fourths (four columns, left and right three fourths) and sixths (a 3×2 grid) |
| WRK-039 | P1 | A half run again becomes two thirds, then one third, then a half again (setting, on at first) |
| WRK-040 | P1 | Resize to an exact size, move to an exact place, both typed in the palette and kept on the screen |
| WRK-041 | P1 | Maximise height, maximise width, move to an edge without resizing, centre without resizing, reasonable size (60 % in the middle) |
| WRK-042 | P1 | Gap setting: pixels around tiled windows and between them |
| WRK-043 | P1 | Restore the size and place a window had before Daylayer tiled it (in memory, until Daylayer quits) |
| WRK-044 | P1 | Minimise all windows on this screen, hide all other windows |
| WRK-045 | P1 | Move a window to the previous screen |
| WRK-050 | P1 | The user's own window commands: a size, a place and an offset in pixels or percent, `50% x 100% right +10 -5%`; `*` keeps a side as it is |
| WRK-051 | P1 | An own command or a layout entry can name its screen, by number or connector (`screen 2`, `screen HDMI-1`) |
| WRK-052 | P1 | Make an own command from a built-in one |
| WRK-053 | P1 | Layouts: up to 32 windows of several apps with their places as parts of the screen, and what each opens (a link, a path or arguments); rename through a copy, change, delete |
| WRK-054 | P1 | Save the windows on the current desktop as a workspace (a "layout" until 2026-12-22) |
| WRK-055 | P1 | Run a layout: start the apps that are missing, wait up to 25 seconds for their windows, place them, and say which did not open or kept a size of their own |
| WRK-056 | P1 | A layout can leave, minimise or close the other windows of the workspace |
| WRK-057 | P1 | Next and previous window of the same app |
| WRK-058 | P1 | Key presets that follow the default keys of Rectangle and Magnet, Spectacle and Windows. Shown first; set and removed only when the user confirms; keys that another Daylayer command has are left out |
| WRK-059 | P1 | Restart the app in front, asking first |
| WRK-070 | P1 | Layout picker: the layouts of this screen, then a place in one; digits, arrows, Enter or the mouse |
| WRK-071 | P1 | "What goes here?": after a window is placed, the other windows for each place that is still free; Escape stops |
| WRK-072 | P1 | Neighbours resize together, for windows that Daylayer placed, down to the smallest size each app allows |
| WRK-073 | P1 | Bar with small layouts at the top of the screen while a window is dragged there |
| WRK-074 | P1 | Go to, or swap with, the window on the left, right, above or below |
| WRK-075 | P2 | Next and previous window in the same place |
| WRK-076 | P2 | Keyboard mode: single keys move, focus and resize windows until Escape; a panel lists them |
| WRK-077 | P1 | A workspace's window can name a GNOME desktop; missing ones are added. With GNOME's dynamic workspaces a desktop that would stay empty is left out |
| WRK-078 | P1 | A workspace can be saved again for another set of monitors; the one that fits is used |
| WRK-079 | P1 | Save what is open into a workspace that is there; what each app opens stays |
| WRK-080 | P1 | GNOME's edge tiling rests only while Daylayer's is on, and is put back, also after a crash |
| WRK-081 | P1 | Say when another extension also moves windows, and let the user choose; never turn it off by itself (WRK-117) |
| WRK-082 | P1 | Six layouts to start from, turned for a screen that is higher than wide, and a chosen layout per monitor |
| WRK-083 | P2 | Larger, smaller, and middle two thirds |
| WRK-084 | P2 | The gap can be only between windows, not at the screen's edges |
| WRK-085 | P1 | Daylayer's own window keys, set only when the user says so; keys that something else has are named. New workspaces then get the first free one of Ctrl+Alt+1 to 9 |
| WRK-086 | P1 | Apps to leave alone when dragging and tiling |
| WRK-087 | P1 | Start panel: waiting, in place, open but not in place, did not open, for each app of a workspace |
| WRK-090 | P2 | Draw a window's place on a grid of 12 by 8 cells, with the mouse or the keyboard |
| WRK-091 | P2 | `daylayer run window.set` with a size, a place and a screen |
| WRK-100 | P1 | One switch, "Arrange windows by mouse", for all that happens while a window is dragged |
| WRK-101 | P1 | Near each side of the screen, a strip with the places that fit there; how near can be set |
| WRK-102 | P2 | The key that shows the layout can be Ctrl, Alt or Super; the right mouse button does the same |
| WRK-103 | P1 | After a drop, the free places show live pictures of the other windows, one place after the other |
| WRK-104 | P1 | A layout for each desktop and screen |
| WRK-105 | P1 | An icon in GNOME's top bar to choose, make and edit layouts, and for automatic tiling |
| WRK-106 | P2 | Layouts as a JSON file, to export and import; checked when read |
| WRK-107 | P1 | The title bar's menu has the best free place, the leftmost, the rightmost and the layouts |
| WRK-108 | P2 | Super with the arrows goes through the places, only when the user turns it on |
| WRK-109 | P2 | Width, colour and roundness of the border around the window in use |
| WRK-110 | P2 | Desktops beside or below each other |
| WRK-111 | P1 | Small desktops in the overview at any side, in a size of the user's |
| WRK-112 | P1 | Close a desktop with a click, drag it to another place, drag windows between desktops |
| WRK-113 | P1 | Names for desktops, GNOME's own setting, and a sign when the desktop changes |
| WRK-114 | P2 | The dash in the overview at the top, or none |
| WRK-115 | P1 | An action for each corner of the screen and for the bottom edge |
| WRK-116 | P1 | The next desktop by scrolling on the top bar or at a side of the screen |
| WRK-117 | P1 | A button that turns off another extension that does the same, never without it |
| WRK-118 | P1 | Layout editor by mouse: click splits, Ctrl+click the other way, right-click takes a place away |

Words, since 2026-12-22: a **layout** is places without apps, a **workspace** is the user's saved set of apps with their places, and GNOME's workspaces are called **desktops** in these features. WRK-053 to WRK-056 say "layout" for what is now a workspace; the file still does too (`layouts` in `windows.json`, next to `zoneLayouts`).

Not built: raising the windows of a workspace together, matching windows by title, changing the layout with the wheel or digits during a drag, WRK-031's list of apps never to save, and the session helpers WRK-032 to WRK-036.

## User experience and implementation

Use capability adapter for window enumeration/control and compositor protocols; X11 EWMH where supported. GNOME Wayland no universal external window control, so P1 app launch group and layout guide are real deliverables even without placement. KDE/other compositor separate probes. Store normalized zone rects and display identity; handle monitor change, app startup timing, multi-instance matching and partial failure.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Create group and launch two apps, preview layout, restore only supported windows, show unavailable positioning controls on GNOME, never falsely report success, keyboard and multi-monitor tests.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
