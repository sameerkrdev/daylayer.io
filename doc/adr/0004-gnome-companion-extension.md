# 0004 — Optional GNOME companion extension

- **Status:** Accepted
- **Date:** 2026-12-10
- **Deciders:** @sameerkrdev

## Context

GNOME's compositor (mutter 51) does not implement ext-data-control or any window-list protocol, so an unfocused app cannot watch the clipboard or list windows on GNOME Wayland. CopyQ ships a GNOME Shell extension for clipboard; Vicinae ships an optional companion extension ("recommended, not required") that exposes clipboard events, window APIs and paste over D-Bus. The original requirement is "no GNOME extension dependency". See [15-architecture-research](../15-architecture-research.md).

## Options

- **A. No extension:** GNOME clipboard history only from focused copies, an explicit "Save clipboard" hotkey and Daylayer's own outputs.
- **B. Optional companion extension (Vicinae model):** Daylayer works fully without it; users who want full GNOME clipboard history install it.

## Decision

Option B. Daylayer never requires the extension: every feature works or degrades honestly without it, and the capability system reports which source is active.

- Lives in `extensions/gnome-shell/` in this repository, GPL-3.0-or-later, published on extensions.gnome.org.
- Scope starts with clipboard change events sent to Daylayer over session D-Bus. Window listing and paste-to-active-window are added only when a module needs them, each by its own ADR or spec change.
- It forwards events only; it holds no history and makes no network calls. Daylayer verifies the D-Bus sender and treats the data like any other clipboard source (filters, retention, pause).
- The clipboard module treats sources as swappable: focused copy, manual save, ext-data-control watcher, X11 watcher, GNOME companion.

## Consequences

- A second codebase (GNOME Shell JavaScript) that must be tested and released for each GNOME version (about every six months).
- Not usable from sandboxed installs (CopyQ reports Flatpak/AppImage cannot register Shell extensions); native packages come first.
- Extension code runs inside GNOME Shell, so it is kept minimal and reviewed with the same security bar as the core.
