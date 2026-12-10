# Project status and decision log

Snapshot 2026-12-10. Documentation and open-source project files created; repository published at github.com/sameerkrdev/daylayer.io. An M0 palette prototype exists (see [results](#m0-palette-prototype--2026-12-10)); no feature, platform validation or domain verification is claimed.

| Workstream | Status |
|---|---|
| Product identity Daylayer / daylayer.io | User selected; ownership unchecked |
| Standalone native app, no extension | User decided |
| Linux first; later macOS/Windows | User decided |
| Fully open source and free | User decided |
| Feature inventory and design proposal | Documented |
| Competitor desk research | Documented with source limits; not hands-on |
| Initial Ubuntu GNOME Wayland | Proposed test target; actual version unknown |
| Qt/C++/QML stack | User decided ([ADR 0001](adr/0001-stack.md)); M0 prototype measured; renderer set by [ADR 0006](adr/0006-software-rendering.md): latency target met, idle memory close (about 55 MiB RSS vs <50) |
| Process model: one resident app + helpers | User decided ([ADR 0003](adr/0003-process-model.md)) |
| Optional GNOME companion extension | User decided ([ADR 0004](adr/0004-gnome-companion-extension.md)); not started |
| Extension model: own protocol, Raycast adapter possible later | User decided ([ADR 0005](adr/0005-extension-model.md)); after core is stable |
| Architecture research | Documented ([15-architecture-research](15-architecture-research.md)) |
| App license | User decided GPL-3.0-or-later ([ADR 0002](adr/0002-license.md)); dependency compatibility audit pending |
| Contribution flow, standards, CI checks | Documented; light enforcement (CI must pass, no force-push on `main`); code CI builds with sanitizers, runs unit tests and C++/QML linters in an Ubuntu 26.04 container |
| IPC, module registry, workers, DB | Not started |
| Clipboard, capture, shortcut feasibility | Not tested |
| All modules | Not started |
| Packaging, CI, public release | Not started |

## Next actionable tasks

- [x] M0: record OS/session versions, GPU drivers, portal implementations (see [15-architecture-research](15-architecture-research.md#test-machine-2026-12-10)); Wayland protocol list still to record.
- [x] Implement minimal Qt UI prototype with accessible keyboard list and warm startup benchmark. Orca not tested.
- [ ] Test GNOME portal screenshot + screen recording, explicit clipboard import, global shortcut paths, placement limitations.
- [ ] Confirm ADR 0001 with the M0 prototype (warm palette P95, idle memory); revisit only if targets fail. Memory missed with OpenGL; [ADR 0006](adr/0006-software-rendering.md) switched to software rendering; still about 5 MiB over.
- [x] Create build system (CMake presets) and code CI.
- [ ] Tighten `main` protection (required reviews, sign-off, commit checks) once there are regular contributors.
- [ ] Implement command registry and artifact/job storage; use module specs for backlog.
- [ ] Verify domain and trademarks independently; no purchase assumed.

## M0 palette prototype — 2026-12-10

Machine: Ubuntu 26.04.1, GNOME Shell 50.1 Wayland, Qt 6.10.2, NVIDIA RTX 4050 Max-Q (driver 620.73.04), AC power, balanced profile, release build. Command: `daylayer --bench N`. "Show to frame" is in-process, from `show()` to the first `frameSwapped`; compositor presentation is not included. Idle is measured with the palette hidden after the show rounds, over 5 s. Memory rows repeated three times; spread under 0.5 MiB.

| Measure | Target | OpenGL, GTK theme (Qt default) | Software, GTK theme | Software, Qt GNOME theme ([ADR 0006](adr/0006-software-rendering.md), now default) |
|---|---|---|---|---|
| Warm show to frame P95 | <150 ms | 4.8–4.9 ms, later 18.8–19.4 ms | 4.5 ms, later 18.7 ms | 19.2–21.7 ms |
| First show to frame | — | 88–178 ms | 9 ms | 15–19 ms |
| Idle RSS | <50 MiB | **158–176 MiB, missed** | **73 MiB, missed** | **55 MiB, missed by 5 MiB** |
| Idle PSS | — | 135–147 MiB | 52 MiB | 40 MiB |
| Idle CPU | <1% | 0.01–0.02% | 0.01–0.02% | 0.00% |

Latency was measured in two sessions. In the later one every configuration, including the GPU one, measured about four times slower than in the first; back-to-back runs showed no difference between renderers, so the change is the machine's state, not the code. Startup to palette built: about 26–41 ms with the software renderer, 414 ms with OpenGL.

- The hotkey fallback client `daylayer toggle` takes P50 20.1 ms, P95 27.0 ms (40 runs), so the fallback path is about 32 ms before the compositor.
- In the OpenGL run, `libLLVM` (43 MiB, loaded by Mesa even with the NVIDIA driver) and NVIDIA libraries (38 MiB) are the largest RSS items. Vulkan used more (266 MiB), as did forcing Mesa EGL (204 MiB). Switching Qt's platform theme changed nothing.
- Qt's GTK platform theme loads GTK, pango and fontconfig (about 20 MiB RSS). Qt's built-in GNOME theme avoids them and still reported dark mode from the portal within 1 s. The Qt libraries (about 25 MiB) are now the largest item. Most library RSS is shared with other processes, which is why PSS is lower.
- Not tested: whether GNOME focuses the palette when a keyboard shortcut runs `daylayer toggle`, Orca, X11, other GPUs.
- Decision: software renderer and Qt's GNOME theme by default ([ADR 0006](adr/0006-software-rendering.md)). GPU-heavy surfaces need a helper process or a new ADR, because Qt chooses the renderer per process.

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
