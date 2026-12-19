# 0014 — Global shortcuts set in Daylayer, through the companion

- **Status:** Proposed
- **Date:** 2026-12-20
- **Deciders:** Sameer Kumar

## Context

Daylayer binds its global shortcuts (palette, screenshot, recording and the keys given to commands) through the XDG GlobalShortcuts portal. On GNOME 50 the portal only takes a preferred key. GNOME decides the final one and asks once, and the user changes it in GNOME Settings, Apps, Daylayer, not in Daylayer. A key that something else already uses is not reported, so Daylayer cannot warn about it.

The maintainer wants shortcuts set and checked in Daylayer itself (INP-001, INP-002, INP-005).

Hard rule 2 in [AGENTS.md](../../AGENTS.md) forbids hidden keyboard hooks, `/dev/input` and private compositor APIs. The optional companion ([ADR 0004](0004-gnome-companion-extension.md)) runs inside GNOME Shell, where `global.display.grab_accelerator()` registers a key the same way GNOME's own settings daemon does through `org.gnome.Shell.GrabAccelerator`. That D-Bus method only accepts GNOME's own programs, so Daylayer cannot call it directly. `grab_accelerator()` refuses a key that is already in use, which gives conflict detection for free.

## Options

1. **Portal only (as before).** Works without the extension and on KDE. Keys are changed in the desktop's settings, and conflicts are not reported.
2. **GNOME custom keybindings through `gsettings`.** Writes into the user's GNOME settings, runs `daylayer toggle` style commands, has no activation token and leaves entries behind when Daylayer is removed.
3. **The companion registers the keys (chosen), the portal stays the fallback.** Keys are set in Daylayer, taken keys are reported, and each press carries an activation token from GNOME Shell. Only with the extension turned on.

## Decision

Option 3. Daylayer keeps one list of keys: the built-in ones and those given to commands, in the palette store. When the companion is running, Daylayer sends the list to it. The companion grabs each key with `grab_accelerator()`, answers which ones were taken, and sends `KeyPressed` with an activation token only to Daylayer. It lets go of every key when Daylayer leaves the bus or the extension is turned off. Without the companion, Daylayer binds the same list through the portal as before. The two are never on at once, so a key does not fire twice.

The companion reads no keys other than the ones Daylayer registered. It sees a press only when GNOME Shell matches one of them.

## Consequences

- Settings shows a key field for each built-in shortcut when the companion runs, and marks keys that are taken by GNOME or another app.
- Without the extension nothing changes: GNOME Settings still owns the keys.
- The built-in keys now live in the palette store, seeded once with Ctrl+Alt+Space, Ctrl+Alt+S and Ctrl+Alt+R.
- Not done: in-app shortcut lists for every window (INP-004 guide page), KDE's own key registration, import and export.
