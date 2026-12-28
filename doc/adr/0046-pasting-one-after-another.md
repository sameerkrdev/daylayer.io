# 0046 — Pasting one after another

- **Status:** Accepted (by the maintainer, 2026-12-28)
- **Date:** 2026-12-28
- **Deciders:** the maintainer
- **Amends:** [ADR 0041](0041-pressing-paste.md)

## Context

[ADR 0041](0041-pressing-paste.md) lets the companion press Ctrl+V once for what the user just picked in the picker window. Two things have changed.

The picker window is gone. The clipboard history, the emoji and the snippets are pages of the palette.

Raycast can also paste the history one clip at a time: a hotkey pastes the newest clip, the next press the one before it. That fills in a form or a list without opening anything. No clip is picked in a list there, so ADR 0041 does not cover it.

## Options

- **A. Leave it out.** The user opens the history for each clip, or gathers clips and pastes them as one text.
- **B. Copy the next clip, and let the user press Ctrl+V.** Two presses for each clip, and on GNOME an app without the keyboard cannot copy, so the companion is needed anyway.
- **C. One paste for each run of the command.** The companion has the method already: `PasteThis`, for the clips in the menu of the top bar's icon.

## Decision

Option C. The limits of ADR 0041 stay, with these changes:

- "The picker" there now means the pages of the palette with the clipboard history, the emoji and the snippets.
- The command "Paste one after another" may paste one clip each time the user runs it, by its hotkey or in the palette. It never runs by itself, and never pastes two clips for one press.
- By hotkey, the clip goes into the window that has the keyboard at that moment, if it is not one of Daylayer's. In the palette, it goes into the window from before, as for a picked clip.
- The first press pastes the newest clip. It starts there again when the user copies something, after a time without a press (60 seconds, a setting), or with the command "Start pasting at the newest again". After the oldest clip it says so and pastes nothing.
- The command has no hotkey until the user gives it one.

## Consequences

- Each pasted clip is on the clipboard afterwards.
- A text brings a new line at its end, which a setting turns off. In an app where a new line sends a message, that sends it. A terminal may run a line that ends so.
- If the user still holds the hotkey's keys after 1.5 seconds, nothing is pasted, but the clip counts as done.
