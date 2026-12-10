# CMD — Command palette and launcher

**Status:** M0 prototype: palette window, global shortcut through the GlobalShortcuts portal (Ctrl+Alt+Space, verified on GNOME 50 Wayland), `daylayer toggle` fallback, title/keyword search over a placeholder registry. No CMD feature implemented. **References:** Raycast, Vicinae, PowerToys Command Palette/Run. See [competitors](../03-competitors.md) for source links.

One searchable keyboard-first entry point for all modules.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| CMD-001 | P0 | Application launcher |
| CMD-002 | P0 | global file/folder search within indexed grants |
| CMD-003 | P0 | search and launch any utility |
| CMD-004 | P0 | calculator with safe expression parser |
| CMD-005 | P0 | unit conversion |
| CMD-006 | P0 | custom terminal commands with preview |
| CMD-007 | P0 | clipboard search |
| CMD-008 | P0 | recent commands |
| CMD-009 | P0 | favorites |
| CMD-010 | P0 | keyboard navigation |
| CMD-011 | P0 | configurable shortcuts |
| CMD-012 | P1 | Emoji and symbol picker |
| CMD-013 | P1 | browser bookmark import with permission |
| CMD-014 | P1 | system settings search |
| CMD-015 | P1 | running application search where supported |
| CMD-016 | P1 | SSH shortcuts |
| CMD-017 | P1 | custom scripts |
| CMD-018 | P1 | quick links |
| CMD-019 | P1 | URL search |
| CMD-020 | P1 | fuzzy ranking |
| CMD-021 | P1 | action submenu |
| CMD-022 | P1 | alias and keyword management |
| CMD-023 | P1 | app launch arguments |
| CMD-024 | P1 | quick math history |
| CMD-025 | P2 | Semantic/AI search |
| CMD-026 | P2 | community modules |
| CMD-027 | P2 | extension SDK |
| CMD-028 | P2 | optional web search and local LLM actions |

## User experience and implementation

Index desktop entries and user-approved files with SQLite FTS5, prioritize exact/alias matches and recency, cancel stale search tasks; safe expression parser; command registry and OS launcher. Use xdg-open or equivalent with structured arguments. No hidden shell execution. Browser import explicit, read-only; running-window integration conditional.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Open launcher with supported shortcut or desktop entry; search app and tool; execute in keyboard-only flow; show a meaningful empty state; malformed expression cannot execute code; no blocking index scan; unsupported global shortcut has setup guide.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
