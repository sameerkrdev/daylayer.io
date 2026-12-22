# 0037 — GNOME's desktops by mouse, through the companion

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** the maintainer

## Context

The maintainer wants windows and desktops arranged by mouse and touchpad in the desktop itself, not from the command palette. Extensions such as V-Shell and Tiling Shell show what people use: small desktops at a chosen side of the overview, their names, hot corners with a choice of action, scrolling to the next desktop, and layouts in the top bar and the title bar's menu.

GNOME has settings for only a little of this: names of desktops, and one hot corner that can be on or off. The rest is inside GNOME Shell.

## Options

- **A. Only GNOME's settings.** Safe, but it gives names and nothing else.
- **B. Replace the overview, as V-Shell does.** Everything is possible. It copies much of GNOME Shell's code, and each GNOME release breaks it.
- **C. Small changes at a few places of GNOME Shell, each with its own switch.** Less is possible, and it stays small.

## Decision

Option C, in new modules of the companion: `desktops.js`, `overviewparts.js`, `windowmenu.js`, `layoutsbutton.js` and `actions.js`. Daylayer sends the settings with `SetDesktops`; an empty object gives GNOME's own ways back.

What it does, only for what is turned on:

- Desktops below each other, through the layout call of Mutter's workspace manager, which extensions may use. GNOME's keys to the left and right then go up and down.
- A strip of small desktops in the overview at the left, right, top or bottom. It uses GNOME's own small desktops, so dragging windows between them is GNOME's code. Names, a close button and reordering are ours.
- The dash at the top, or none.
- Hot corners and the bottom edge with GNOME's own pressure barriers. While the user has something else at the top left, GNOME's corner there rests.
- Scrolling on the top bar, and on one line of pixels at a side.
- A small sign with the desktop's name.
- Rows in the title bar's menu, and an icon in the top bar, with the layouts (part of `SetTiling`).
- Super with the arrows goes through the places only if the user turns that on.

Names are GNOME's own setting, `org.gnome.desktop.wm.preferences workspace-names`. They stay when the feature is turned off, as they are the user's words.

How it stays safe:

- What is changed is put back when the feature is turned off, when Daylayer leaves the bus, and when the extension is turned off, which includes the lock screen. Nothing is written to a file, so after a crash GNOME starts as it always does.
- Each part starts on its own. One that fails is off, with one line in the log, and the rest goes on.
- Not over an app in full screen, and not while the mouse button is held.

`TurnOff` turns off another GNOME extension that does the same. Only Daylayer may call it, only a button that names the extension does, and it never turns off the companion itself. GNOME's Extensions app turns it on again. This changes ADR 0028, where Daylayer never did that.

`LayoutPickedOn` tells Daylayer which layout the user chose for which desktop: a screen's connector, a number and an id.

**Rule 2 of AGENTS.md** forbids private compositor APIs. Mutter's own interface and GNOME Shell's exported classes are open to every extension, but some methods used here start with an underscore: GNOME promises nothing about them. No setting, permission or protection is got around. The maintainer decided on 2026-12-22 that the rule says so: "The companion may call unexported methods of GNOME Shell's user interface, within the limits of ADR 0037 and ADR 0038."

## Consequences

- A new GNOME release can break single parts. They then turn off by themselves; the names have to be checked for each release. A file of GNOME Shell that is gone altogether stops the whole companion, as its imports are fixed.
- Left out, as it needs the overview or the dash replaced: the dash at the left or right, another app grid, other animations, and the search moved.
- Ubuntu Dock and Dash to Dock take the dash's place, so the dash setting does nothing with them.
- A layout for a desktop belongs to its number. Closing or moving a desktop does not take it along.
- The corner that GNOME has is taken to be at the top left. For languages written from right to left it is at the other side; that is not handled.
- It was run only in a private headless GNOME 50 on 2026-12-22, not by hand. Names were checked against the source of GNOME Shell 50 and Mutter's introspection data.
