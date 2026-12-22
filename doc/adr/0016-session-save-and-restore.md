# 0016 — Saving the session and bringing it back after login

- **Status:** Proposed
- **Date:** 2026-12-21
- **Deciders:** @sameerkrdev

## Context

Logging out of GNOME closes every app, and nothing comes back at the next login: it feels like a restart. GNOME has no session restore. macOS reopens windows at login, and Windows brings back some apps.

The maintainer wants Daylayer to save what was open before logout and bring it back after login: apps and windows, workspaces, browser tabs, terminals with their folders and programs, projects in editors, open documents and folders. It should come back by itself, from a command, or from a file to click. Named sessions ("Work", "College") should be saved and opened at any time too.

The workspace manager and the tiling manager (WRK) need the same parts: a list of windows, starting apps, telling which new window belongs to which app, and moving windows to a workspace and a place. The companion extension already lists windows and moves them ([ADR 0009](0009-companion-windows-and-clipboard.md)).

What Linux allows:

- A running program cannot be frozen and thawed later as it was. CRIU needs root and does not handle desktop apps. Unsaved text, scroll positions and filled forms come back only when the app saves them itself, as browsers and code editors do.
- On GNOME Wayland only the companion can list windows with their workspace, monitor, size and state, and move them. Without it, Daylayer can only start the apps again.
- Each app knows its own state best: browsers restore their tabs, editors their files. What Daylayer can read from outside is the command line and working folder of a process (`/proc/<pid>/cmdline`, `/proc/<pid>/cwd`) and the window title.
- A Wayland session management protocol, which would let apps reopen in their own places, is being worked on upstream. How far GNOME and the toolkits are is not checked.

## Options

- **A. Start the same apps again, nothing more.** Simple, works without the companion. Windows land wherever GNOME puts them; tabs and folders depend on each app.
- **B. Apps, windows and places through the companion, plus a helper per kind of app.** Saves each window's app, workspace, monitor, size and state, and for known kinds of app what to open: the browser's own session, a terminal's folder, an editor's project, a viewer's file. Brings back what it can and says what it could not.
- **C. Wait for the Wayland session management protocol.** Exact places for apps that support it, but nothing today, and old apps never.

## Decision

Option B, with A as the fallback without the companion, and C used later where apps support it. Built in four steps, each one used by the next:

1. **Apps and windows** (WRK-028 to WRK-031): save apps, workspaces, monitors, sizes and states; start the apps again; match each new window to the saved one; move it into place; report what did not come back (WRK-016).
2. **Helpers per kind of app** (WRK-032 to WRK-036): browsers, terminals, code editors, documents, Files.
3. **Named sessions** (WRK-037): save the current session under a name and open it any time. These are the workspace manager's app groups (WRK-001).
4. **The tiling manager** uses the same window matching and placement.

When it saves:

- Before the session ends: Daylayer asks GNOME's session manager to be told before logout and shutdown, and saves then.
- Every few minutes as well, so a crash or a flat battery does not lose the session.

When it brings it back, as the user chooses in Settings:

- A notification at login, "Bring back your 14 windows?", with a button. This is the first choice.
- Automatically at login.
- From the palette ("Restore last session"), `daylayer restore`, or a `.desktop` file to click.

Rules:

- Off until the user turns it on. Window titles, links and paths are personal.
- Saved only on this computer, in a folder only the user can read (folder 0700, files 0600), as the clipboard history is. No network.
- Private browser windows are never saved. The user can list apps never to save.
- A saved command (`npm run dev`) is never run again by itself: it is listed, and the user starts it with one press.
- Daylayer never reports a window as restored when it did not come back.

## Consequences

- One set of parts serves session restore, app groups and the tiling manager.
- Full restore of places needs the companion; without it, apps come back but GNOME places them.
- Each helper follows one app's files or command line, which can change between versions. A helper that cannot read its app falls back to starting the app.
- Browser tabs come back through the browser's own restore. Reading tab lists directly (Firefox's `sessionstore.jsonlz4`, Chromium's `Sessions` folder) is possible but not needed for step 1 or 2.
- Programs that were running in a terminal start again from the beginning, not where they were.
- Nothing is built or tested yet. The window layouts of 2026-12-22 (WRK-053 to WRK-056) use what step 1 needs: a list of windows with app, argument, screen and place as parts of the screen (`core/window/layout.h`), matching of new windows, and placing through the companion. The session format holds the same entries, now `WorkspaceWindow`. Step 1 without the notice before logout was built on 2026-12-22 (`app/launcher/tiling.cpp`): saved while windows change, offered by a notification at login. Not tested.
