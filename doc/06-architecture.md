# Architecture proposal

A native Qt Quick UI and C++ core are recommended, not yet selected by the user. No extension dependency. Start as a modular monolith with process isolation for heavy/untrusted work, not distributed microservices.

```mermaid
flowchart TD
  UI[Qt Quick native UI: palette/dashboard/editors/widgets] --> IPC[Versioned local IPC]
  CLI[daylayer CLI] --> IPC
  IPC --> CORE[Per-user daemon: registry/events/settings/jobs]
  CORE --> STORE[SQLite + artifact store]
  CORE --> ADAPTER[OS capability adapters]
  CORE --> WORK[Supervised media/OCR/AI workers]
  ADAPTER --> PORTAL[XDG portal / PipeWire / supported Wayland or X11]
  WORK --> STORE
```

## Processes

- `daylayer`: single-instance native UI process; multiple own windows; load editors lazily; secondary launches forward command. Keep hotkey UI responsiveness measurable.
- `daylayerd`: per-user session process; owns settings, indexes, capability probe, shortcut registry and job scheduler. No root; runs only enabled monitors; background off switch.
- `daylayer-worker`: isolated media, OCR and model jobs with bounded RAM/threads, timeouts, cancellation and restart; external programs launched with argv, no shell interpolation. Separate worker per risky job or pool after measurement. Daemon must not accept remote network calls.
- `daylayerctl`: local CLI to invoke registered actions, inspect jobs and check capabilities; structured output. Sensitive content not printed by default.

## Contracts

`CommandDescriptor {id, module, title, keywords, inputsSchema, requiredCapabilities, requiredPermissions, risk, defaultShortcut, resultTypes}`. `CommandRequest {requestId, actionId, args, userGesture, source}`. `ActionResult {status, artifacts, errorCode, userMessage, recovery}`. Validate all at daemon boundary; do not trust UI-supplied permission flags. Stable IDs allow discovery and migrations. `Capability {id, state, provider, reason, checkedAt}`. `Job {id, actionId, phase, progress?, cancelable, inputRefs, outputRefs, error}`. Progress may be indeterminate; no fake percentages.

Events: `JobStarted/Progress/Finished/Failed`, `ArtifactCreated/Updated/Deleted`, `PermissionChanged`, `CapabilityChanged`, `ShortcutChanged`, `ModuleEnabled`, `SettingsChanged`. Bounded event queues with resync snapshot after disconnect. Version IPC and negotiate compatibility. Unix-domain socket in `$XDG_RUNTIME_DIR/daylayer` (0700 dir, 0600 socket) or QLocalServer with verified peer credentials; D-Bus for platform APIs. Windows/macOS IPC adapter later. Single daemon writer to SQLite, transactions, WAL with backup/checkpoint handling. No cross-user access.

## Data and files

SQLite tables: modules, settings, commands, shortcuts, permissions, artifacts, artifact_tags, clipboard_entries, notes, note_revisions, tasks, workspace_presets, workflow_recipes, jobs, rename_journal, model_manifests, schema_migrations. FTS5 for explicitly indexed note/file/OCR text; sensitive clipboard indexing optional. File metadata stored separately from blobs. Artifact ID, kind, path, MIME, origin, createdAt, hash, size, derivedFrom, sensitivity, userTags. Store source vs output immutably when appropriate; undo journal for file actions; never delete source on failed export.

Linux paths: `$XDG_CONFIG_HOME/daylayer`, `$XDG_DATA_HOME/daylayer`, `$XDG_CACHE_HOME/daylayer`, `$XDG_STATE_HOME/daylayer`, `$XDG_RUNTIME_DIR/daylayer`; use standard defaults. Cache is disposable; backups/export include data and manifest, exclude temp and credentials. Use atomic temp→rename on same filesystem; handle cross-device copy/verify/delete as separate confirmed steps. DB migrations transactional; recover crash jobs, check disk free, cleanup temporary outputs, preserve partial files if resumable and user approves.

## Main flows

Capture: command → capability/consent → portal/session → image artifact → preview/editor → OCR or redaction → export/copy. Recording: start source → permission → stream → encode to recoverable file → stop → timeline → export. Rename: explicit folder grant → scan → proposals → preview conflicts → commit journal → undo. Clipboard: supported event or manual import → filter MIME/size/sensitive hints → optional persistence → search/copy. Workspace: resolve apps → launch → wait for backend window handles if available → arrange or report partial success. Automation: trigger → validate capability and scope → run safe actions → explicit confirm high-risk steps → journal.

## Suggested future repository

```text
apps/desktop/        # QML screens and UI models
apps/daemon/         # lifecycle, local IPC
apps/cli/
core/{commands,events,storage,jobs,permissions,artifacts}/
modules/{launcher,clipboard,capture,recorder,media,workspace,input,system,files,notes,ai,automation}/
platform/{linux,macos,windows}/
workers/{media,ocr,ai,downloader}/
ui/{tokens,components,icons}/
tests/{unit,integration,platform,ui,fixtures}/
packaging/          # deb, AppImage, Flatpak manifests later
cmake/              # build helpers
doc/                # current documentation
```

## Reliability and performance

No GPU-only renderer/inference requirement: software fallback if supported; cap concurrent CPU/GPU jobs, throttle monitors when hidden, watchdog worker processes, stream media rather than loading all bytes, cache bounded thumbnails. On unsupported graphics backend fail gracefully and provide diagnostics. Publish benchmark methodology, no guaranteed hardware-independent numbers. Architecture changes require ADRs.
