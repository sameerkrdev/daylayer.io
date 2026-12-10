# Roadmap and acceptance

No committed dates. Deliver a thin vertical slice before expanding. P0 means desired public MVP only after feasibility gate; P1 next release; P2 later. See catalog for per-feature priorities.

| Milestone | Scope | Acceptance gate |
|---|---|---|
| M0 Feasibility | Qt prototype; portal capture/stream; clipboard focus/history; shortcuts; monitor/overlay limits | Document real GNOME Wayland behavior with OS/backend versions, test permission denial, no extension installed; approve stack ADR |
| M1 Foundation | Resident app process (UI + core library), helper supervision, registry, local socket IPC, settings, storage, jobs, module on/off, error/capability system | GUI responsive during mock job, crash/restart preserves settings, unauthorized IPC rejected, disabled module has no worker |
| M2 P0 | Palette apps/files/calculator, manual clipboard + supported history, capture/editor/OCR, notes/sticky fallback, color picker, Awake | keyboard-only workflows; offline OCR; capture consent/deny; note recovery; timed inhibit release; unsupported features clearly labeled |
| M3 System | File preview and batch rename, resource monitor, workspace app groups, shortcuts, supported tiling/gestures | collision-safe rename/undo, monitor missing sensor handling, partial workspace report, no hidden input hook |
| M4 Media | Media toolbox, downloader, recording, timeline | local conversion, cancel/retry, source intact, recording stop/audio consent, subtitle file export and safe filenames |
| M5 Local AI | Whisper, classification, renaming, semantic search, optional LLM | model license/size explicit, offline inference, confidence/review, no auto file changes, cancellation/GPU fallback |
| M6 Ecosystem | Automation recipes, community modules, additional Linux adapters | permission scoping, untrusted script isolation, versioned manifest/API, documentation and compatibility tests |
| M7 Cross-platform | Windows/macOS adapters | platform capability matrix, native OS permissions, signed installers, regression suite |

## Tests

Unit: command validation, ranking, duration and units, clipboard dedupe/retention, path sanitization, rename cycles/conflicts, note recovery, timestamp conversions, subtitle generation, capability logic. Integration: portal mock and actual sessions, IPC auth, SQLite migrations, worker cancel/restart, FFmpeg fixture outputs, image redaction flattening, no network during offline jobs. UI: keyboard navigation, focus restoration, IME, high DPI, dark/light, reduced motion, screen reader, drag/drop. Platform: Ubuntu GNOME Wayland fresh profile with no extensions, mixed DPI and multi-monitor, sleep/lock, missing portal, KDE Wayland and X11 separately. Security: malicious media, filenames, oversized inputs, symlinks, unexpected downloader URLs, stale model manifests, race conditions. Release: clean install/update/rollback/uninstall; no root persistent daemon; docs and licenses available.

## Definition of done

Code + tests + docs + source/third-party notices + capability/fallback + accessibility + security review + measured performance where relevant. A feature only goes into release notes if verified. Prioritize fewer excellent workflows over many incomplete utilities.
