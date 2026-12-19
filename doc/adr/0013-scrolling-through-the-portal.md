# 0013 — Scrolling for screenshots through the RemoteDesktop portal

- **Status:** Accepted
- **Date:** 2026-12-17
- **Deciders:** @sameerkrdev

## Context

A scrolling screenshot (CAP-025) joins what passes an area while a page scrolls. The maintainer wants Daylayer to scroll the page by itself too, also when the area is dragged to the bottom of the screen. Scrolling another app is synthetic input, which hard rule 2 in [AGENTS.md](../../AGENTS.md) forbade.

## Options

- **A. Only the user scrolls.** No new permission. No scrolling by itself.
- **B. The RemoteDesktop portal.** A public interface. The desktop asks the user in its own dialog and shows its sharing icon meanwhile.
- **C. The GNOME companion.** It could scroll without a dialog, through GNOME's private interfaces. Rejected for that.

## Decision

Option B for scrolling by itself, next to option A. Rule 2 gets this one exception:

- Daylayer only moves the pointer into the area and scrolls. It asks the portal for a pointer, never for a keyboard or touch, and presses no button.
- Only during a scrolling screenshot that the user started, and only after the user allowed it in the desktop's dialog.
- It pauses when the pointer leaves the area. Stop, a second press of the screenshot shortcut, or the end of the page ends it.
- The permission lasts until Daylayer ends. The token that stands for it is kept in memory and never stored.
- Where the user scrolls, Daylayer asks for screen sharing only, as for a recording.

Frames come from the ScreenCast stream. `daylayer-recorder --scroll on` joins them, with no new dependency.

## Consequences

- GNOME's dialog is called "Remote Desktop", and its "Allow Remote Interaction" switch is off at first. Daylayer says so when it was left off.
- The portal cannot limit the session to scrolling. While it runs, Daylayer could also click; that it does not is a promise of the code, in `platform/linux/screencast_session.cpp`.
- Pasting into other apps and all other synthetic input stay forbidden.
- Checked in a private headless GNOME 50 only. Other desktops are not tested.
