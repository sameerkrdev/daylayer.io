# 0028 — Tiling and layouts through the companion

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

Daylayer can move windows by command ([ADR 0009](0009-companion-windows-and-clipboard.md)). Users of FancyZones, Windows 11, Rectangle and GNOME's Tiling Assistant expect more: places that appear while a window is dragged, a layout picker, neighbours that resize together, windows that go back to a monitor that returns, and workspaces that open several apps in place.

On GNOME Wayland only GNOME Shell knows that a window is being dragged, where the pointer is then, and which monitor is which. Only GNOME Shell can draw under a window that is being dragged. The companion did none of this, and said that it writes no files.

GNOME has its own edge tiling (`org.gnome.mutter edge-tiling`). With two at work, a window dropped at an edge moves twice.

## Options

- **A. Commands and keys only.** Nothing new in the companion. No dragging, which is what most people use.
- **B. The companion only reports, Daylayer draws.** Daylayer's windows cannot be placed or put under a dragged window on GNOME Wayland, and each pointer movement would cross the bus.
- **C. The companion draws and follows drags, with settings and layouts that Daylayer sends.** More code inside GNOME Shell, but it is idle until Daylayer asks.
- **D. Tell users to install a tiling extension.** Nothing to build. Its layouts and Daylayer's workspaces would not know of each other.

## Decision

Option C, in its own module, `tiling.js`.

What the companion does, only after Daylayer called `SetTiling` and only for what is turned on:

- It listens to the start and end of window drags. During a drag, and only then, it reads the pointer and the Ctrl and Alt keys 60 times a second, as GNOME's own edge tiling needs too. It does not read other keys, and nothing about the pointer leaves GNOME Shell.
- It draws the places, the bar at the top, the layout picker, "What goes here?", the border around the window in use, the keyboard mode and the panel of a workspace that opens. The picker, the list and the keyboard mode take the keyboard, visibly, until Escape or a choice.
- It resizes neighbours only when Daylayer placed them, and never below the smallest size an app allows.
- `Screens` also gives each monitor's connector, maker, model, serial number, scale and whether it is the first. `ListWindows` also tells whether a window is always on top or on all desktops.

Signals go to Daylayer alone, like all others. `WindowEvent` carries a window's number, its app's id and one word (opened, closed, moved, placed). `ScreensChanged` carries nothing, `LayoutPicked` a connector and a layout's id, `ModeKey` the id of a command. **A window title is never in a signal.** Titles are shown in "What goes here?" inside GNOME Shell, and are otherwise only in the answer of `ListWindows`, as before.

GNOME's edge tiling:

- It is turned off only while Daylayer's own is on, and only if it was on.
- What it was is noted in `~/.local/state/daylayer/edge-tiling`, one word, in a folder only the user can read. This is the one file the companion writes. It is needed when GNOME Shell crashes in between.
- It is put back when the user turns Daylayer's off, when Daylayer leaves the bus, when the extension is turned off, and at the next start if a note is still there. If the extension is gone altogether, Daylayer does it at its next start.

Other extensions that move windows (Tiling Assistant, Tiling Shell, Forge, PaperWM, Pop Shell) are looked for with `gnome-extensions list --active` when the user opens the Windows page. Daylayer says that both place windows and asks. It never turns another extension off.

Everything is off until the user turns it on. A small grid to draw a window's place on, as some tools have, is left out: a patent claim on it was found and not verified.

**2026-12-22, later:** the maintainer was told of the patent claim and decided to build that grid all the same (WRK-090), so the last sentence above no longer holds. `Show` takes `grid`, which places only the window used last, through the same code as the picker. The patent claim has **still not been verified**. The maintainer should have it looked at before a release.

**2026-12-22, round five (proposed with [ADR 0037](0037-desktops-in-the-companion.md)):** places also come at the left, right and bottom edge, the right mouse button does the same as Ctrl during a drag, the free places show live pictures of the other windows, and there are layouts per desktop, an icon in the top bar, rows in the title bar's menu and, if the user wants, Super with the arrows. A button in the settings may now turn off another extension that places windows. Daylayer still never does so by itself.

## Consequences

- No rule is weakened: no input is made up, no device is read, no private interface is called. ADR 0004's "writes no files" gets the one exception above.
- More of Daylayer runs inside GNOME Shell, where an error can disturb the desktop. The module is separate and does nothing without `SetTiling`.
- With the older companion, or none, Daylayer says what is missing. GNOME loads the new one only after logging out and in.
- Wayland windows cannot be told apart by which document they show, so a workspace matches windows by app only.
- Dragging with a touch screen or a pen has not been tried.
- The companion's part was run with a virtual mouse and keyboard in a private headless GNOME Shell 50.1. It was not tested on a real desktop.
