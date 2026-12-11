# 0008 — Recording toolbar as a separate X11 process

- **Status:** Accepted
- **Date:** 2026-12-11
- **Deciders:** @sameerkrdev

## Context

The recording toolbar must stay above other windows, or the user loses pause, drawing and stop as soon as they click a large window. GNOME gives Wayland apps no way to ask for that ([17-capture-research](../17-capture-research.md)). GNOME does offer it to X11 apps, which run through XWayland, and places their windows where they ask.

Tested on GNOME 50.1 (Wayland, one 1920×1080 screen, scale 1): with the X11 window marked "always on top", a newer, focused Wayland window under it was reported as fully covered; without the mark it was not. A maximized window is expected not to be kept on top, so the toolbar's window is not maximized.

## Options

- **A. Leave it:** the toolbar is covered by any window the user clicks.
- **B. A separate X11 process for the toolbar only:** nothing to install. Costs a second Qt process while recording and a small protocol between the two.
- **C. The GNOME companion extension ([ADR 0004](0004-gnome-companion-extension.md)):** can keep the window on top, but the user must install it and log out, and GNOME updates can break it.
- **D. The whole app on X11:** rejected; it would give up Wayland for every window to fix one.

## Decision

Option B.

- The resident process starts its own executable as `daylayer recording-toolbar` when a recording starts, with `QT_QPA_PLATFORM=xcb` when it is itself on Wayland and `DISPLAY` is set.
- The two talk over the child's stdin and stdout. The resident process writes one JSON object per line (recording, paused, problem, screen name, recorded area as fractions of the screen); the toolbar writes `stop`, `pause` or `resume` lines, and `hidden` or `shown` when it keeps itself out of the video. The toolbar ends when its stdin closes, so it cannot outlive the resident process.
- If it fails to run on X11 it is started again on Wayland, where it works as before but can be covered.
- Clicks outside the toolbar reach the apps below through an X11 input shape, set with `xcb_shape_rectangles` from the library that Qt's X11 plugin already loads. Qt has no call for it, and no build dependency is added.
- No extension, no root, no synthetic input and no keyboard hooks. The toolbar gets keys only while its own window has the keyboard.

## Consequences

- The toolbar knows where its window is, so it no longer guesses where the recorded area is (except on the Wayland fallback).
- While recording there is a second process with its own copy of the preferences; `Preferences.reload()` picks up changes when a window becomes active.
- Other X11 apps can see X11 input that goes to the toolbar, as with any X11 app.
- It depends on XWayland. If GNOME drops it, the fallback applies.
- Not tested: full-screen apps, several monitors, fractional scaling, other desktops.
