# Architecture

C++20 + Qt 6 QML ([ADR 0001](adr/0001-stack.md)), software-rendered in the resident process ([ADR 0006](adr/0006-software-rendering.md)). One resident app process with helper processes for heavy or fragile work ([ADR 0003](adr/0003-process-model.md)), not distributed services. No GNOME extension dependency; an optional companion extension adds GNOME-only capabilities ([ADR 0004](adr/0004-gnome-companion-extension.md)). Research behind these choices: [15-architecture-research](15-architecture-research.md).

```mermaid
flowchart TD
  subgraph APP[daylayer: one resident process]
    UI[QML UI: palette, dashboard, editors, widgets] --> CORE[Core library: registry, events, settings, jobs, permissions]
    CORE --> STORE[SQLite + artifact store]
    CORE --> ADAPTER[Platform adapters]
  end
  CLI[daylayer CLI] -->|Unix socket| CORE
  CORE --> WORK[daylayer-worker: media / OCR / AI]
  CORE --> CLIP[Clipboard watcher helper]
  CORE --> EXT[Extension processes, later]
  ADAPTER --> PORTAL[XDG portals over D-Bus / PipeWire / Wayland or X11]
  GNOME[Optional GNOME companion extension] -->|session D-Bus| CLIP
  WORK --> STORE
```

## Processes

- `daylayer`: single-instance resident process started at login (systemd user service or Background portal), restarted by systemd on crash. Holds the UI, command registry, settings, SQLite (single writer), job scheduler, shortcut registry and capability probe. Only the palette window is pre-built; other windows load on demand and unload on close. No root; runs only enabled monitors; never accepts network connections.
- `daylayer-worker`: isolated media, OCR and model jobs with bounded RAM/threads, timeouts, cancellation and restart; external programs launched with argv, no shell interpolation. Separate worker per risky job or pool after measurement.
- `daylayer-recorder`: one process per recording; gets screens through the ScreenCast portal, and the webcam and sound from PipeWire ([ADR 0007](adr/0007-capture-and-recording-engine.md), [ADR 0011](adr/0011-webcam-and-sound.md)). It also lists devices and shows the webcam before a recording.
- Recording toolbar: while recording, the same binary as `daylayer recording-toolbar`, an X11 client on GNOME Wayland so that it stays on top ([ADR 0008](adr/0008-recording-toolbar-x11.md)).
- Clipboard watcher: helper process where background clipboard access exists (ext-data-control, X11, or the optional GNOME companion); restarted when it stops answering keep-alives.
- Extension processes: later, per [ADR 0005](adr/0005-extension-model.md).
- CLI: the same `daylayer` binary with subcommands (`toggle`, which shows the palette; none, which shows the app window; `run <id>`, which runs one palette command, `jobs`, `capabilities`) talking to the running instance; structured output; sensitive content not printed by default. `daylayer toggle` is the hotkey fallback when the GlobalShortcuts portal is unavailable.
- The core is a library under `core/` that does not link Qt GUI or QML, so a headless daemon can be split out later.

## Contracts

`CommandDescriptor {id, module, title, keywords, inputsSchema, requiredCapabilities, requiredPermissions, risk, defaultShortcut, resultTypes}`. `CommandRequest {requestId, actionId, args, userGesture, source}`. `ActionResult {status, artifacts, errorCode, userMessage, recovery}`. Validate every request at the core boundary (CLI, helpers, extensions); do not trust caller-supplied permission flags. Stable IDs allow discovery and migrations. `Capability {id, state, provider, reason, checkedAt}`. `Job {id, actionId, phase, progress?, cancelable, inputRefs, outputRefs, error}`. Progress may be indeterminate; no fake percentages.

Events: `JobStarted/Progress/Finished/Failed`, `ArtifactCreated/Updated/Deleted`, `PermissionChanged`, `CapabilityChanged`, `ShortcutChanged`, `ModuleEnabled`, `SettingsChanged`. Bounded event queues with resync snapshot after disconnect. Version IPC and negotiate compatibility. Unix-domain socket in `$XDG_RUNTIME_DIR/daylayer` (0700 dir, 0600 socket) or QLocalServer with verified peer credentials; D-Bus for platform APIs (portals called directly through QtDBus). Windows/macOS IPC adapter later. Single writer (the app process) to SQLite, transactions, WAL with backup/checkpoint handling. No cross-user access.

## Data and files

SQLite tables: modules, settings, commands, shortcuts, permissions, artifacts, artifact_tags, clipboard_entries, notes, note_revisions, tasks, workspace_presets, workflow_recipes, jobs, rename_journal, model_manifests, schema_migrations. FTS5 for explicitly indexed note/file/OCR text; sensitive clipboard indexing optional. File metadata stored separately from blobs. Artifact ID, kind, path, MIME, origin, createdAt, hash, size, derivedFrom, sensitivity, userTags. Store source vs output immutably when appropriate; undo journal for file actions; never delete source on failed export.

Linux paths: `$XDG_CONFIG_HOME/daylayer`, `$XDG_DATA_HOME/daylayer`, `$XDG_CACHE_HOME/daylayer`, `$XDG_STATE_HOME/daylayer`, `$XDG_RUNTIME_DIR/daylayer`; use standard defaults. Cache is disposable; backups/export include data and manifest, exclude temp and credentials. Use atomic temp→rename on same filesystem; handle cross-device copy/verify/delete as separate confirmed steps. DB migrations transactional; recover crash jobs, check disk free, cleanup temporary outputs, preserve partial files if resumable and user approves.

## Main flows

Capture: command → capability/consent → portal/session → image artifact → preview/editor → OCR or redaction → export/copy. Recording: start source → permission → stream → encode to recoverable file → stop → timeline → export. Rename: explicit folder grant → scan → proposals → preview conflicts → commit journal → undo. Clipboard: supported event or manual import → filter MIME/size/sensitive hints → optional persistence → search/copy. Workspace: resolve apps → launch → wait for backend window handles if available → arrange or report partial success. Automation: trigger → validate capability and scope → run safe actions → explicit confirm high-risk steps → journal.

## Suggested future repository

```text
app/                # daylayer executable: QML screens, UI models, CLI subcommands, local socket
core/{commands,events,storage,jobs,permissions,artifacts}/
modules/{launcher,clipboard,capture,recorder,media,workspace,input,system,files,notes,ai,automation}/
platform/{linux,macos,windows}/
workers/{media,ocr,ai,downloader,clipboard}/
extensions/gnome-shell/  # optional GNOME companion (ADR 0004)
extensions/browser/      # optional browser extension (ADR 0035)
ui/{tokens,components,icons}/
tests/{unit,integration,platform,ui,fixtures}/
packaging/          # deb, AppImage, Flatpak manifests later
cmake/              # build helpers
doc/                # current documentation
```

## Reliability and performance

No GPU-only renderer/inference requirement: software fallback if supported; cap concurrent CPU/GPU jobs, throttle monitors when hidden, watchdog worker processes, stream media rather than loading all bytes, cache bounded thumbnails. On unsupported graphics backend fail gracefully and provide diagnostics. Publish benchmark methodology, no guaranteed hardware-independent numbers. Architecture changes require ADRs.

## Smart Files subsystem

FIL owns scanner, scope policy, rule engine, proposal planner, journal/commit service and index coordination. AI workers return typed evidence-bearing suggestions only. AUT owns trigger scheduling; watcher events are untrusted hints and require rescan, stable size/mtime and deduplication. CMD, CAP, REC, DWN and MED submit file references through the existing command registry. New local tables: folder_grants, file_index, file_fingerprints, extraction_evidence, file_embeddings, organizer_rules, proposed_batches, file_operations, undo_events, watcher_checkpoints, classification_feedback. Persist operation intent before filesystem change and reconcile on restart; no SQLite/filesystem atomicity assumption. Same-volume no-clobber rename, cross-volume verified staged copy with explicit confirmation and recoverable source handling. See [Smart Files](16-smart-files.md).
