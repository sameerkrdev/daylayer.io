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
| Qt/C++/QML stack | Proposed; ADR/prototype pending |
| App license | User decided GPL-3.0-or-later ([ADR 0002](adr/0002-license.md)); dependency compatibility audit pending |
| Contribution flow, standards, CI checks | Documented; light enforcement (CI must pass, no force-push on `main`); no code CI yet |
| IPC, module registry, workers, DB | Not started |
| Clipboard, capture, shortcut feasibility | Not tested |
| All modules | Not started |
| Packaging, CI, public release | Not started |

## Next actionable tasks

- [ ] M0: record OS/session versions, GPU drivers, portal implementations and protocols.
- [ ] Implement minimal Qt UI prototype with accessible keyboard list and warm startup benchmark.
- [ ] Test GNOME portal screenshot + screen recording, explicit clipboard import, global shortcut paths, placement limitations.
- [ ] Decide native framework after evidence; write ADR-001. (ADR-002 license: done.)
- [ ] Create monorepo/build system and code CI (formatting configs and contribution guide exist).
- [ ] Tighten `main` protection (required reviews, sign-off, commit checks) once there are regular contributors.
- [ ] Implement command registry and artifact/job storage; use module specs for backlog.
- [ ] Verify domain and trademarks independently; no purchase assumed.

Decisions proposed by assistant: tagline, module IDs, priority assignments, palette/visual tokens, Qt recommendation and storage/IPC boundaries. These can change without altering user-established scope. Research blockers: exact ClearShot domain refers to calendar AI; similar capture products are separately documented; Jellykit domain ambiguity; VideoSucks unavailable publicly; no hands-on tests. See sources.
