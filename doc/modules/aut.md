# AUT — Automation, community modules and developer tools

**Status:** Started as palette commands: scripts, aliases, groups, projects, ports, containers (AUT-006 to AUT-010, AUT-012, AUT-014 in part). Community store: proposed. **References:** Raycast/Vicinae scripts, PowerToys, Kando, BetterTouchTool. [How extension stores work](../18-launcher-research.md#how-other-stores-work), [ADR 0010](../adr/0010-community-extension-store.md). See [competitors](../03-competitors.md) for source links.

Reuse commands as workflows and make the ecosystem extensible.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| AUT-001 | P0 | Typed command registry |
| AUT-002 | P0 | developer quick commands |
| AUT-003 | P0 | app/tool search |
| AUT-004 | P0 | safe action input validation |
| AUT-005 | P0 | shared job and artifact history |
| AUT-006 | P1 | Docker container inspection/explicit controls |
| AUT-007 | P1 | Git repository shortcuts |
| AUT-008 | P1 | port and process search |
| AUT-009 | P1 | open project in editor |
| AUT-010 | P1 | SSH profiles |
| AUT-011 | P1 | scoped environment profiles |
| AUT-012 | P1 | user-owned scripts |
| AUT-013 | P1 | manual action chains |
| AUT-014 | P1 | command aliases |
| AUT-015 | P1 | local CLI |
| AUT-016 | P1 | workflow presets |
| AUT-017 | P1 | file watch with explicit grants |
| AUT-018 | P2 | Permission-based community module SDK |
| AUT-019 | P2 | script store |
| AUT-020 | P2 | event/schedule triggers |
| AUT-021 | P2 | visual workflow builder |
| AUT-022 | P2 | versioned manifests |
| AUT-023 | P2 | signed/auditable updates |
| AUT-024 | P2 | plugin isolation |
| AUT-025 | P2 | import/export recipes |
| AUT-026 | P2 | restricted AI tool calling |
| AUT-027 | P2 | optional package suggestion for command-not-found |
| AUT-028 | P2 | no automatic installs or unrestricted shell |

## User experience and implementation

One typed action bus, job scheduler and artifacts. Scripts run explicit argv in worker under user permissions; no shell interpolation or implicit Docker socket privilege. Plugins require security design and isolation tests before store; no Raycast compatibility promise. Trigger recipes bounded, logged without sensitive contents; confirmations for irreversible actions.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Invoke same command via palette and CLI; invalid parameters rejected; cancel workflow; permission denied leads to clear message; file watcher avoids feedback loop; unsigned/untrusted modules not silently executed.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
