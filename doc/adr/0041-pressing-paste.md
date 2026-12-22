# 0041 — Pressing paste for what the user picked

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** the maintainer

## Context

A click on a clip should put it into the text box the user was in, as Win+V does. [ADR 0015](0015-typing-through-the-input-method.md) does this through GNOME's input method. Many apps do not report a text box there: most X11 apps, and Chromium and Electron apps in their usual setup. Pictures and files cannot go that way at all. In these cases the clip was only copied, and the maintainer saw it as broken. Other clipboard extensions for GNOME paste everywhere, by pressing the paste keys.

## Options

- **A. Only copy there.** Safe, and one more step for the user in the apps they use most.
- **B. The RemoteDesktop portal.** A dialog, and the right to press any key at any time.
- **C. One press of Ctrl+V by the companion.** GNOME Shell lets an extension make a virtual keyboard. It needs no dialog and no root.

## Decision

Option C, where the input method does not reach, and for pictures and files. Rule 2 of AGENTS.md gets this exception:

- Only right after the user picked a clip, an emoji or a snippet in Daylayer's picker, and once for each time it was opened.
- Only into the window that had the keyboard when the shortcut was pressed. If it does not have the keyboard back within 1.5 seconds, or the user still holds Ctrl, Shift, Alt or Super then, nothing is pressed.
- Only Ctrl+V, or Ctrl+Shift+V in terminals. The caller cannot choose keys.
- The same for a clip picked in the menu of Daylayer's icon in the top bar (CMD-187): there the window is the one with the keyboard when the clip is clicked, and the companion copies the clip first (`PasteThis`), as Daylayer has no window that could.
- Only Daylayer may ask for it, as for all of the companion.

## Consequences

- What was picked is on the clipboard afterwards. With the input method it is not.
- An app where Ctrl+V does something else does that.
- A keyboard layout without the letter V pastes nothing; what was picked is still copied.
- A terminal that Daylayer does not know by its name gets Ctrl+V.
