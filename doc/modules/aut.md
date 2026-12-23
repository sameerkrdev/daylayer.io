# AUT — Automation, community modules and developer tools

**Status:** Started as palette commands: scripts, aliases, groups, projects, ports, containers (AUT-006 to AUT-010, AUT-012, AUT-014 in part). Extension kit and store (AUT-018, AUT-019, AUT-022 to AUT-024, AUT-030 to AUT-041): written on 2026-12-22, not tested by hand; the store is not open. Developer tools window (AUT-042 to AUT-046): built on 2026-12-23, see [progress](../09-progress.md) for what was tested. **References:** Raycast/Vicinae scripts, PowerToys, Kando, BetterTouchTool. [How extension stores work](../18-launcher-research.md#how-other-stores-work), [ADR 0010](../adr/0010-community-extension-store.md). See [competitors](../03-competitors.md) for source links.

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
| AUT-030 | P2 | Extension protocol 1: JSON lines, strict limits, stale answers dropped |
| AUT-031 | P2 | Pages drawn by Daylayer: list with sections and accessories, grid, detail with Markdown, form |
| AUT-032 | P2 | Action panel, toast and notification of an extension |
| AUT-033 | P2 | Cards of extensions above the empty palette |
| AUT-034 | P2 | Arguments and preferences of an extension; passwords in the keyring |
| AUT-035 | P2 | Programs of extensions run on use, rest when idle, are stopped when they hang or flood |
| AUT-036 | P2 | Sandbox with bubblewrap, and consent for each version without it |
| AUT-037 | P2 | Signed list and checked packages; a list older than the last is refused |
| AUT-038 | P2 | Store page: search, installed, updates with new permissions, pictures, uninstall |
| AUT-039 | P2 | Withdrawn extensions are turned off, with the reason |
| AUT-040 | P2 | Developer kit: Python and Node modules, templates, examples, `daylayer extension new`, `check` and `run`, a folder read again on change, log |
| AUT-041 | P2 | Public repository prepared in `store/`: checks, packing, signing, review checklist |
| AUT-042 | P1 | Databases: PostgreSQL, MySQL, SQLite, ClickHouse, Redis, MongoDB and Kafka; what is in them, queries, server activity, CSV ([ADR 0044](../adr/0044-developer-tools.md)) |
| AUT-043 | P1 | Web requests: method, headers, body, sign-in, values to fill in, saved requests, curl in and out |
| AUT-044 | P1 | Docker monitor: containers with their use, images, volumes, networks, logs, start, stop, delete after a question |
| AUT-045 | P1 | Kubernetes monitor: clusters, namespaces, 13 kinds of objects, logs, details, restart, delete a pod after a question |
| AUT-046 | P2 | Texts: regular expressions with replacing, compare two texts, the text tools of the palette |

## User experience and implementation

One typed action bus, job scheduler and artifacts. Scripts run explicit argv in worker under user permissions; no shell interpolation or implicit Docker socket privilege. Plugins require security design and isolation tests before store; no Raycast compatibility promise. Trigger recipes bounded, logged without sensitive contents; confirmations for irreversible actions.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Extensions of others

Decisions: [ADR 0033](../adr/0033-extension-protocol.md) (protocol), [ADR 0034](../adr/0034-extension-sandbox.md) (sandbox), [ADR 0010](../adr/0010-community-extension-store.md) (store). The feature is off at first.

| Part | Where |
|---|---|
| Manifest, protocol, package, signed list | `core/extensions/`, tested in `tests/unit/test_extensions.cpp` |
| Program and sandbox | `app/extensions/extension_process.*`, `sandbox.*`, tested in `test_extension_process.cpp` |
| Pages, preferences, cards, folders | `app/extensions/extensions.*`, `app/qml/palette/ExtensionPage.qml` |
| Store | `app/extensions/extension_store.*`, `app/qml/settings/StorePage.qml` |
| For authors | `sdk/`, `app/extensions/extension_cli.*`, [site/store](../../site/store/README.md) |

Left out: pictures in rows, reading the clipboard, categories, compiled extensions, updates in the background, a filter for hosts and Raycast extensions.

## Acceptance tests

Invoke same command via palette and CLI; invalid parameters rejected; cancel workflow; permission denied leads to clear message; file watcher avoids feedback loop; unsigned/untrusted modules not silently executed.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
