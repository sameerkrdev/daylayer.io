# 0042 — Mouse tools in the companion

- **Status:** Proposed (asked for by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** the maintainer

## Context

The maintainer asked for mouse tools as PowerToys has them: find the pointer, show clicks, lines through the pointer, and a jump to another screen. On Wayland an app does not know where the pointer is while it is over other apps, and cannot move it.

AGENTS.md rule 2 forbids reading `/dev/input`, hidden hooks and synthetic input.

## Options

- **A. A program that reads the mouse device.** It needs rights that let it read every key. Refused.
- **B. The companion asks GNOME Shell.** The shell knows where the pointer is and which buttons are held (`global.get_pointer()`), and extensions use this for menus and windows already.

## Decision

Option B, in `mouse.js`. When a shake is a shake is worked out in `mouselogic.js`, which knows nothing of the shell and is tested with Node.

- It follows the pointer only while a tool that needs it is on. The feature is off at first.
- Apps get the clicks, not the shell. So while the ring is on, the held buttons are looked at 33 times a second. What was clicked is not known.
- Positions and clicks are not stored, logged or sent to Daylayer.
- The jump to the next screen moves the pointer with Clutter's `warp_pointer`. **This is an exception to rule 2**, only for this command, only when the user runs it, and only to the middle of a screen. No button and no key is pressed.

## Consequences

- The ring, the lines and the light are in screenshots and recordings, which is wanted for presentations.
- Without the companion there are no mouse tools.
- The ring costs a little power while it is on.
