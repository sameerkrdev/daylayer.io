# 0024 — Typing answers, translations and snippets into the app

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

[ADR 0015](0015-typing-through-the-input-method.md) lets the companion type an emoji, a symbol or a text clip that the user picked, after the emoji or clipboard shortcut. Raycast pastes more: a calculator's answer with Ctrl+Enter, and a translation. Copying and pasting them takes one more key press and overwrites the clipboard.

## Options

- **A. Copy only.** Nothing new. One more key press.
- **B. Type them the same way.** The same method, window check and limits as ADR 0015, for more kinds of text.

## Decision

Option B. The exception of ADR 0015 also covers:

- an answer of the calculator, when the user chooses **Paste into the app** (Ctrl+Enter),
- a translation, when the user presses **Paste** in the translation window,
- a snippet that the user picked, or whose keyword the user typed ([ADR 0023](0023-snippet-expansion.md)).

Everything else in ADR 0015 stays: only what the user chose, right after choosing it, only into the window that had the keyboard when Daylayer's shortcut was pressed, only into a text box, never a key press. A new method, `CanType`, tells Daylayer whether there is such a text box without moving any window; the palette offers **Paste into the app** only then.

## Consequences

- One shortcut types once, as before.
- With the older companion, or none, the palette does not offer it, and the translation window copies.
- `CanType` was tested in a headless GNOME Shell 50.1. The palette and the translation window were not tested on a real desktop.
