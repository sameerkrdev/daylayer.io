# Roadmap and acceptance

No committed dates. Deliver a thin vertical slice before expanding. P0 means desired public MVP only after feasibility gate; P1 next release; P2 later. See catalog for per-feature priorities.

| Milestone | Scope | Acceptance gate |
|---|---|---|
| M0 Feasibility | Qt prototype; portal capture/stream; clipboard focus/history; shortcuts; monitor/overlay limits | Document real GNOME Wayland behavior with OS/backend versions, test permission denial, no extension installed; approve stack ADR |
| M1 Foundation | Resident app process (UI + core library), helper supervision, registry, local socket IPC, settings, storage, jobs, module on/off, error/capability system | GUI responsive during mock job, crash/restart preserves settings, unauthorized IPC rejected, disabled module has no worker |
| M2 P0 | Palette apps/files/calculator, manual clipboard + supported history, capture/editor/OCR, notes/sticky fallback, color picker, Awake | keyboard-only workflows; offline OCR; capture consent/deny; note recovery; timed inhibit release; unsupported features clearly labeled |
| M3 System | File preview, batch rename and Smart Files deterministic dry-run organizer (FIL-028–039), resource monitor, workspace app groups, shortcuts, supported tiling/gestures | collision-safe rename/move and journal recovery, protected-folder exclusion, cleanup review, monitor missing sensor handling, partial workspace report, no hidden input hook |
| M4 Media | Media toolbox, downloader, recording, timeline | local conversion, cancel/retry, source intact, recording stop/audio consent, subtitle file export and safe filenames |
| M5 Local AI | Whisper, classification, content-aware naming, evidence-backed file search/Q&A, optional LLM (FIL-040–053; AI-029–034) | model license/size explicit, offline inference, confidence/review, page/timecode citation checks, no auto file changes, cancellation/GPU fallback |
| M6 Ecosystem | Automation recipes, Smart Files watched folder rules and controlled auto-sort (FIL-054–061), community modules, additional Linux adapters | permission scoping, watcher restart/reconcile, deterministic preapproval and undo, untrusted script isolation, versioned manifest/API, documentation and compatibility tests |
| M7 Cross-platform | Windows/macOS adapters | platform capability matrix, native OS permissions, signed installers, regression suite |

## Screenshot manager order (proposed)

The [Clevershot](20-clevershot-research.md) features, in the order to build them. No dates.

1. **Quick wins, no new dependency:** the card after each screenshot (CAP-045), pin (CAP-026), timer (CAP-002), repeat last area (CAP-024), window capture (CAP-001), pixel ruler (CAP-030), magnifier (CAP-039), copy the newest screenshot (CAP-046). The card's "copy text" waits for step 3.
2. **Library:** CAP-021, screenshots from other apps (CAP-047), join pictures (MED-034), pictures to PDF (MED-008), shrink to a size (MED-031).
3. **Reading text (OCR):** CAP-020, then search (CAP-035, CAP-051), word-snapping highlights (CAP-048), hiding private information (CAP-049), names (FIL-019) and bug reports (CAP-050). Needs a new dependency, so it needs the maintainer's approval.
4. **Tidy:** renaming and templates (FIL-029, FIL-030, FIL-036), cleanup review (FIL-034, FIL-064), sorting and rules (FIL-062, FIL-063), old screenshots to the Trash (FIL-065).
5. **Later:** scrolling capture (CAP-025), cut out the subject (CAP-041), HEIC and TIFF (MED-035).

## Tests

Unit: command validation, ranking, duration and units, clipboard dedupe/retention, path sanitization, rename cycles/conflicts, note recovery, timestamp conversions, subtitle generation, capability logic. Integration: portal mock and actual sessions, IPC auth, SQLite migrations, worker cancel/restart, FFmpeg fixture outputs, image redaction flattening, no network during offline jobs. UI: keyboard navigation, focus restoration, IME, high DPI, dark/light, reduced motion, screen reader, drag/drop. Platform: Ubuntu GNOME Wayland fresh profile with no extensions, mixed DPI and multi-monitor, sleep/lock, missing portal, KDE Wayland and X11 separately. Security: malicious media, filenames, oversized inputs, symlinks, unexpected downloader URLs, stale model manifests, race conditions. Release: clean install/update/rollback/uninstall; no root persistent daemon; docs and licenses available.

## Definition of done

Code + tests + docs + source/third-party notices + capability/fallback + accessibility + security review + measured performance where relevant. A feature only goes into release notes if verified. Prioritize fewer excellent workflows over many incomplete utilities.

## Smart Files milestone gates

M3: operate on synthetic fixtures and an explicitly selected test folder; no overwrite, no deletion, prove interrupted journal recovery and collision-safe undo. M5: locally classify and extract from a labeled document/media corpus; report precision/coverage per language, verify every answer citation, require review on all AI proposals. M6: prove watcher debounce, overflow recovery, exclusions, stable downloads and restart idempotency; enable automatic writes only after user preapproves deterministic rules. No new top-level milestone or independent app required. See [detailed plan](16-smart-files.md).
