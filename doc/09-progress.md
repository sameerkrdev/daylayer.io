# Project status and decision log

Snapshot 2026-12-10. Documentation and open-source project files created; repository published at github.com/sameerkrdev/daylayer.io. No source code, executable, dependency installation, platform validation, domain verification, or completed features claimed.

| Workstream | Status |
|---|---|
| Product identity Daylayer / daylayer.io | User selected; ownership unchecked |
| Standalone native app, no extension | User decided |
| Linux first; later macOS/Windows | User decided |
| Fully open source and free | User decided |
| Feature inventory and design proposal | Documented |
| Competitor desk research | Documented with source limits; not hands-on |
| Initial Ubuntu GNOME Wayland | Proposed test target; actual version unknown |
| Qt/C++/QML stack | User decided ([ADR 0001](adr/0001-stack.md)); prototype pending |
| Process model: one resident app + helpers | User decided ([ADR 0003](adr/0003-process-model.md)) |
| Optional GNOME companion extension | User decided ([ADR 0004](adr/0004-gnome-companion-extension.md)); not started |
| Extension model: own protocol, Raycast adapter possible later | User decided ([ADR 0005](adr/0005-extension-model.md)); after core is stable |
| Architecture research | Documented ([15-architecture-research](15-architecture-research.md)) |
| App license | User decided GPL-3.0-or-later ([ADR 0002](adr/0002-license.md)); dependency compatibility audit pending |
| Contribution flow, standards, CI checks | Documented; light enforcement (CI must pass, no force-push on `main`); no code CI yet |
| IPC, module registry, workers, DB | Not started |
| Clipboard, capture, shortcut feasibility | Not tested |
| All modules | Not started |
| Packaging, CI, public release | Not started |

## Next actionable tasks

- [x] M0: record OS/session versions, GPU drivers, portal implementations (see [15-architecture-research](15-architecture-research.md#test-machine-2026-12-10)); Wayland protocol list still to record.
- [ ] Implement minimal Qt UI prototype with accessible keyboard list and warm startup benchmark.
- [ ] Test GNOME portal screenshot + screen recording, explicit clipboard import, global shortcut paths, placement limitations.
- [ ] Confirm ADR 0001 with the M0 prototype (warm palette P95, idle memory); revisit only if targets fail.
- [ ] Create monorepo/build system and code CI (formatting configs and contribution guide exist).
- [ ] Tighten `main` protection (required reviews, sign-off, commit checks) once there are regular contributors.
- [ ] Implement command registry and artifact/job storage; use module specs for backlog.
- [ ] Verify domain and trademarks independently; no purchase assumed.

Decisions proposed by assistant: tagline, module IDs, priority assignments, palette/visual tokens and storage/IPC details. These can change without altering user-established scope. Research blockers: exact ClearShot domain refers to calendar AI; similar capture products are separately documented; Jellykit domain ambiguity; VideoSucks unavailable publicly; no hands-on tests. See sources.

## File Florist scope update — 2026-12-10

| Workstream | State | Milestone |
|---|---|---|
| File Florist official-site research | Documented, no hands-on verification | Planning |
| Smart Files expansion: 34 FIL + 6 AI requirements | Specified; implementation not started | M3/M5/M6 |
| Deterministic organizer, journal and cleanup review | Not started | M3 |
| Local extraction, semantic search and Q&A | Not started | M5 |
| Scoped folder watcher and approved automatic rules | Not started | M6 |

- [ ] Prototype no-clobber filesystem transactions, crash recovery and protected root exclusions.
- [ ] Build synthetic document/media fixtures and define multilingual evaluation dataset.
- [ ] Select and audit local models; benchmark CPU-only and optional accelerator paths.
- [ ] Implement watcher reconciliation and explicit rule consent after journal verification.

Decision: keep the existing 13 modules, extend FIL under Smart Files and reuse AI/AUT; new priorities and phase allocation are proposals. No code or tests completed.
