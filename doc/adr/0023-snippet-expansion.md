# 0023 — Expanding snippets as their keyword is typed

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

Raycast, Espanso and TextExpander replace a keyword such as `;sig` with its snippet while the user types in any app (CLP-032). They do it by reading every key. Hard rule 2 in [AGENTS.md](../../AGENTS.md) forbids hidden keyboard hooks, and [ADR 0015](0015-typing-through-the-input-method.md) says that the companion never keeps the text around the cursor. The feature must not lose what the user types and must not see passwords.

## Options

- **A. Reading keys** (`/dev/input`, a key hook, or Espanso's way). Needs root or a group that can read every key in every app, passwords included. Rejected.
- **B. An IBus engine that the user turns on as an input source.** The official way to process typing, but every key goes through it: it would have to redo keyboard layouts, dead keys and Compose, it takes the place of the user's own engine (Chinese, Japanese and others need theirs), and an error or a slow answer in it loses or delays typing. Apps mark their password boxes, but a password typed at a terminal prompt is not marked, and the engine would get it key by key. Rejected.
- **C. Reading the text that apps report to GNOME's input method.** Through the Wayland text-input protocol an app tells the input method the text around its cursor, so that it can correct or complete words. GNOME Shell announces it as `surrounding-text-set` on `Main.inputMethod`. The companion can look at that text for a keyword and replace it with `delete_surrounding()` and `commit()`. No key is read, held back or changed, so nothing typed can be lost before it reaches the app.
- **D. A key that expands the word before the cursor.** Needs the same text as C at that moment. The picker (Ctrl+Alt+V, then the Snippets tab) does nearly the same, in all apps.

## Decision

Option C, with these limits:

- Off until the user turns it on in Settings, Everyday tools. Without keywords, or while it is off, the companion does not listen to the signal.
- The companion looks at 40 characters before and after the cursor at most. It holds the last look in memory, to tell typing from moving the cursor, and nothing more. Text never leaves the extension: only the keyword that was found goes to Daylayer, over the session bus, to Daylayer alone.
- Password and PIN boxes, and boxes marked as sensitive or hidden, are left alone. As a second safeguard, GTK reports only bullets for them.
- Apps the user lists are left alone.
- The keyword must still stand before the cursor of the same window when the text goes in. Daylayer waits for a pause of 40 ms between keys first: while a key is on its way to the app, the replacement could take away the wrong characters. Someone who types on without such a pause gets no expansion, and keeps the text.
- A snippet with questions opens the picker, and goes in place of the keyword after the last answer.

This adds a second reading exception to rule 2, next to ADR 0015: the companion may read the text that an app reports to the input method, for the user's own keywords only, while the user has this on.

## Consequences

- It works in apps that report the text around the cursor: GTK 4 was tested; other toolkits are expected to and were not. Terminals, X11 apps, and Chromium or Electron apps without Wayland input methods mostly report nothing, so nothing happens there. The picker stays for them.
- `{cursor}` stays without effect, as an input method cannot move the caret. `{selection}` is empty, as typing replaced it. `{clipboard}` comes from the clipboard history, because GNOME does not show the clipboard to an app without the keyboard; with the history off it is empty.
- No injection delay setting: text goes in at once, not key by key.
- Tested on 2026-12-22 in a headless GNOME Shell 50.1 with a GTK 4 text view, password entry and PIN entry: replacing at once and after a space, two in a row, inside words, long texts, snippets with accents, a snippet that ends in its own keyword, an app on the list, moving the cursor over a keyword, password boxes, and typing at 10 to 60 ms a key. In that test keys 30 ms apart or closer left the text as typed, and keys 60 ms apart expanded. Not tested: keywords with accents, other toolkits, a real desktop.
- The extension changes, so it needs a logout. Until then Daylayer says so once.
