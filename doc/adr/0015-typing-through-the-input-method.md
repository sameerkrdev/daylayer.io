# 0015 — Typing an emoji or a clip through GNOME's input method

- **Status:** Accepted
- **Date:** 2026-12-20
- **Deciders:** @sameerkrdev

## Context

The maintainer wants the emoji picker and the clipboard history to work like Windows' Win+. and Win+V. They should open at the text cursor, and the emoji or text picked should go into the text box the user was typing in, without the clipboard. Putting text into another app is synthetic input, which hard rule 2 in [AGENTS.md](../../AGENTS.md) forbade.

## Options

- **A. Copy, and the user pastes.** No new permission. One more key press, and the clipboard is overwritten.
- **B. Fake key presses** (RemoteDesktop portal or `/dev/uinput`). A dialog, or root, for every keyboard event, and it can type anything anywhere. Rejected.
- **C. GNOME's input method, through the companion.** GNOME Shell commits text to the focused text box with `Main.inputMethod.commit()`, which is how its own on-screen keyboard types emoji. Apps get the text as an input method's text, through the Wayland text-input protocol, not as key presses. The same object reports where the text cursor is (`cursor-location-changed`).

## Decision

Option C, with option A where C does not work. Rule 2 gets this one exception:

- Only through the optional companion extension ([ADR 0004](0004-gnome-companion-extension.md)).
- Only the emoji, symbol or text clip the user picked, right after picking it, and only into the window that had the keyboard when the user pressed the emoji or clipboard shortcut. If that window does not get the keyboard back within 1.5 seconds, nothing is typed.
- Only when that window had a text box with the input method when the shortcut was pressed. Otherwise the picker copies, as before.
- No key presses, no other text, no other windows. Pictures are never typed; they are copied.
- The companion keeps only the position of the text cursor and which window it belongs to, never the text around it.

The companion places the next Daylayer window that opens within two seconds under the text cursor, or at the pointer when the app does not report one.

## Consequences

- Apps without the text-input protocol (most X11 apps, Chromium and Electron apps without Wayland input methods turned on) get the copy and paste of option A.
- Without the companion nothing changes: the palette opens where it does and copies.
- GNOME could change `Main.inputMethod`; the companion is tied to GNOME Shell versions anyway.
- All other synthetic input stays forbidden.
- Not tested on a real desktop yet.
