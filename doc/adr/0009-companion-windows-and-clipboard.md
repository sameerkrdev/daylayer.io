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
| `Do(window, what)` | One action from a fixed list: activate, close, minimise, show the desktop, dismiss notifications, quit all apps and so on. Until 2026-12-22 it also placed windows in 14 places |
| `Do(0, "notes-above")` | Added 2026-12-22: keeps Daylayer's own notes window over the others (NOT-050). It is found by app and title; no other window is touched |
| `Do(0, "chat-above")`, `Do(0, "chat-below")` | Added 2026-12-22: keeps Daylayer's own AI chat window over the others, or no longer (AI-088). Found by app and the end of its title |
| `Do(0, "capture-above")`, `Do(0, "capture-below")` | Added 2026-12-27: puts Daylayer's own capture screen and ruler over windows that are kept above, and back while a file dialog is open. Found by app and title |
| `Do(0, "started:<token>")` | Added 2026-12-27: ends the busy cursor of one activation token, for commands from the top bar that open no window |
| `Frame(window)`, `MoveResize(window, x, y, width, height)` | Added 2026-12-22: where a window is and the free area of its screen, and putting it at a rectangle. Daylayer works out the place (`core/window/tiling.cpp`) |
| `App(id, what)` | Added 2026-12-22: quit, force quit (as GNOME's "not responding" dialog), hide or restart the app of a `.desktop` file |
| `BlockApps(ids)` | Added 2026-12-22: quits these apps now and whenever they start, until the list is empty or Daylayer leaves the bus; focus time uses it |
| `AppBlocked(id)` signal | Added 2026-12-22: `BlockApps` has just quit this app, so that focus time can offer to snooze it |
| `Screens` | Added 2026-12-22: each screen's rectangle and the part of it that is free of panels, for window layouts. `ListWindows` also gives each window's `.desktop` file, process number, rectangle, screen, whether it is on the workspace shown, maximised or fullscreen, and whether it has a dialog open. `Do` also knows `here`: to the workspace shown, not minimised, in front |
| `WatchFront(on)`, `Front(id, fullscreen)` signal | Added 2026-12-22: tells which app has the keyboard and whether its window fills the screen. Off unless the user turned on quitting unused apps or resting keys in fullscreen apps; it ends when Daylayer leaves the bus |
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
