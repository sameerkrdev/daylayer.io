# 0039 — Widgets on the desktop, and the monitor's numbers in the top bar

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

The maintainer wants sticky notes, clocks, a calculator, resources and other widgets on the desktop itself, moved with the mouse, and a resource monitor.

On GNOME Wayland an app cannot put a window below the others, on every desktop, or at a place of its choice. GNOME Shell does not support the layer-shell protocol that other desktops have for this. Only something inside GNOME Shell can draw there, and only it can add words to the top bar.

What the widgets show (notes, calendar, weather, players, numbers) is already known to Daylayer. A fault inside GNOME Shell can end the user's session.

## Options

- **A. Ordinary windows.** No companion needed. They cover other windows or are covered by them, cannot be placed, and show in the window switcher.
- **B. The companion shows widgets that load their own data.** GNOME Shell would read files, ask websites and keep settings.
- **C. The companion only draws and reports; Daylayer has the data, the settings and the files.** More messages on the bus, but one place for each kind of data and very little that can go wrong in GNOME Shell.
- **D. X11 desktop windows.** GNOME 50 has no X11 session, and Wayland clients cannot ask for the type.

## Decision

Option C.

- **Where they are.** One layer in GNOME Shell's window group, above the wallpaper and the window of a desktop icons extension and below every other window.
- **What crosses the bus.** `SetWidgets` has all settings and widgets, `WidgetData` what they show, `ShowWidgets` brings them above the windows, `SetNumbers` has the words for the top bar. The signal `WidgetEvent` goes only to Daylayer: what was moved, ticked, pressed or written. The companion refuses calls from anyone but Daylayer, as before.
- **Files.** Daylayer writes them. A sticky note is a Markdown file under `Sticky/` in the notes folder, saved with the rules of the notes window: whole or not at all, and both versions kept when another program changed it. The companion keeps a text that Daylayer has not confirmed, also while the screen is locked, and sends it again. The list of widgets is `desktop-widgets.json`, readable by the user only.
- **Text is text.** Notes and names are shown as plain text. Bold and other marks are made from Markdown after everything the user wrote has been escaped.
- **Asking only when seen.** The companion asks for new contents, and only for widgets that no window covers on the desktop in use. Without one, Daylayer reads nothing.
- **Faults.** `widgets.js` is loaded when the user first turns widgets on. If it does not load or fails, the widgets are off, with one line in the log, and the rest of the companion goes on.
- **One private part of GNOME Shell** is touched: `WorkspaceBackground._createWindows`, so that widgets move along when the desktop changes. It is put back when the widgets go. Without it the widgets would only blink.
- **Turning off another extension.** The settings page names a known extension with the same job. Only when the user presses the button there does Daylayer run `gnome-extensions disable` for that one, and it says how to turn it on again. This goes further than [ADR 0028](0028-tiling-in-the-companion.md), where Daylayer only opens the Extensions app.
- **Network.** Only the weather widget, only after the user typed a place, to open-meteo.com. The widget says so before.

The monitor reads `/proc` and `/sys` as the user. It asks for no administrator rights, so some graphics cards tell nothing. It ends only the user's own processes, after a question.

## Consequences

- Widgets need the companion. Without it the settings page says so and offers to turn it on. After an update they work after the next login.
- What a widget shows can be read by anyone who sees the desktop. The clipboard widget says that before it is added. All widgets are gone while the screen is locked, as extensions are off then.
- New GNOME versions can change the parts used here. The companion names the versions it supports.
- Another desktop with layer-shell can later get a window of Daylayer's own from the same data.
- Not yet: widgets in the pictures of the overview, and the list of widgets in a backup.
