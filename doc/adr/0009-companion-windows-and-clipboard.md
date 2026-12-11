# 0009 — Windows and clipboard through the GNOME companion

- **Status:** Proposed (built; waiting for the maintainer)
- **Date:** 2026-12-11
- **Deciders:** @sameerkrdev

## Context

[ADR 0004](0004-gnome-companion-extension.md) allows an optional GNOME Shell extension and starts it with clipboard events only. Window listing needs its own decision. The palette should switch, move and tile windows as Raycast, Rectangle and PowerToys do (WRK-006, WRK-007, WRK-010, WRK-014), and GNOME Wayland gives that to Shell extensions only.

## Options

- **A. Clipboard only.** Window features stay unavailable on GNOME.
- **B. Clipboard and windows.** The extension also lists windows and moves one when asked.
- **C. Option B, and pasting into other apps.** This needs synthetic input, which AGENTS.md rules out.

## Decision

Option B. The extension in `extensions/gnome-shell/companion@daylayer.io/` offers four methods on the session bus and nothing else.

| Method | What it does |
|---|---|
| `ListWindows` | Titles, app names, icons and workspaces of normal windows |
| `Do(window, what)` | One action from a fixed list: 14 places, activate, close, minimise and so on |
| `WatchClipboard(on)` | Starts or stops sending copied text to Daylayer. Off until the user turns clipboard history on |
| `SkipFlash` | GNOME's white flash and sound are left out of the next screenshot, if it comes within two seconds. Daylayer freezes the screen before the user selects, so GNOME's flash comes too early; Daylayer shows its own when the picture is taken. The extension takes no picture: the portal and its permission stay as they are |

- It answers only the program that owns the bus name `io.daylayer.Daylayer`. Copied text goes to that program alone, not to everyone on the bus.
- Text that a password manager marks as secret (`x-kde-passwordManagerHint`) and text over 100,000 characters is not sent.
- It keeps no history, writes no files and makes no network calls.
- Daylayer installs the files; the user turns the extension on. Everything else works without it.

## Consequences

- **Known weakness:** any program of the same user could take the bus name while Daylayer is not running, and then list windows or watch the clipboard. Such a program can already read the user's files; the extension does not claim to stop it.
- The extension must be tested for each GNOME release. Tested on GNOME 50 in a private headless session on 2026-12-11; not tested in a normal session.
- No pasting into other apps. The user presses Ctrl+V.
