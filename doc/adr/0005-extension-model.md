# 0005 — Third-party extension model

- **Status:** Accepted (design direction; implementation after the core modules are stable)
- **Date:** 2026-12-10
- **Deciders:** @sameerkrdev

## Context

Raycast and Vicinae run TypeScript/React extensions in Node workers and render a serialized UI tree natively; PowerToys Command Palette runs each extension as a separate process and renders list/detail/form pages; KRunner accepts out-of-process runners over D-Bus. Nobody truly sandboxes extensions; they rely on review and process isolation. See [15-architecture-research](../15-architecture-research.md).

## Options

- **A. Own protocol only.**
- **B. Raycast-compatible runtime now** (Vicinae model).
- **C. Own protocol first, designed so a Raycast-compatibility adapter can be added later.**

## Decision

Option C.

- No third-party extensions until the built-in modules are stable (matches "no arbitrary plugins in P0" in [10-security-governance](../10-security-governance.md)).
- Built-in modules are compiled in and use the same `CommandDescriptor` / `CommandRequest` / `ActionResult` contract from day one.
- Extensions are separate programs in any language, speaking versioned JSON messages over stdin/stdout. They return host-rendered pages (list, detail, form, actions); they never draw their own UI.
- Each extension has a manifest with ID, version, API version, commands and requested permissions; Daylayer enforces permissions at its boundary and can kill the process.
- Command lists are cached from manifests so extensions are not started at login (Command Palette lesson).
- A Raycast adapter (a Node program that runs Raycast extensions and speaks this protocol) is a possible later ADR, not planned work.

## Consequences

- No extension ecosystem at launch.
- The page model must be rich enough for a later Raycast adapter: lists with sections and accessories, detail with Markdown, forms, action panels.
- No Node runtime in the base package.
