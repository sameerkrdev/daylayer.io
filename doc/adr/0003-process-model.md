# 0003 — Process model

- **Status:** Accepted (supersedes the `daylayerd` + UI split proposed in 06-architecture)
- **Date:** 2026-12-10
- **Deciders:** @sameerkrdev

## Context

Every fast launcher researched keeps a resident process with its window built in advance: Vicinae server, KRunner daemon, PowerToys Command Palette "warm launch", Raycast. Fragile code is isolated in separate processes: CopyQ's clipboard monitor (restarted on missed keep-alives), OBS's browser helper, Command Palette's extensions. See [15-architecture-research](../15-architecture-research.md).

## Options

- **A. One resident app process plus helpers:** UI, registry, settings, storage and jobs in one `daylayer` process; fragile or heavy work in helper processes.
- **B. Separate headless daemon plus UI process:** core survives UI crashes, but both processes must stay resident for a fast palette, and every UI interaction crosses IPC.

## Decision

Option A.

- `daylayer`: single-instance resident process, started at login (systemd user service or Background portal autostart), restarted by systemd on crash. Holds the UI, command registry, settings, SQLite (single writer), job scheduler and capability probe. Only the palette window is pre-built; other windows load on demand and unload on close.
- `daylayer-worker`: helper processes for media, OCR and AI jobs, with resource limits, timeouts and cancellation.
- Clipboard watcher: a helper process wherever background clipboard access exists (ext-data-control, X11, or the optional GNOME companion of [ADR 0004](0004-gnome-companion-extension.md)); restarted if it stops answering.
- Extension hosts: out-of-process, per [ADR 0005](0005-extension-model.md).
- CLI: `daylayer <subcommand>` talks to the running instance over a Unix socket in `$XDG_RUNTIME_DIR/daylayer` with peer-credential checks. `daylayer toggle` is the hotkey fallback.
- The core (`core/`) is a library that does not link Qt GUI or QML modules, so a headless daemon can be split out later without rewriting it.

## Consequences

- Much less IPC to design and version now; the socket API covers only CLI, automation and helpers.
- A UI crash stops background features until systemd restarts the process; jobs and timers are persisted in SQLite so they resume or report as interrupted.
- `daylayerctl` and `daylayerd` names are dropped from the docs.
