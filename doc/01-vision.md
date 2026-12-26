# Vision, brand and product principles

## Identity

- Product: Daylayer
- Domain: daylayer.io (chosen; registration and trademarks not checked)
- Primary tagline: The missing layer of your desktop.
- Secondary copy: Your desktop. Supercharged. / All the tools you need. One native application.
- Brand character: quiet, capable, precise, approachable, not gimmicky. The logo is the day, a sun, rising over layers, on indigo: day + layer (user decided 2026-12-27; until then a D made of the layers of a sunrise; not checked against trademarks). See [the design system](05-design-system.md).

## Problem

Linux desktop power users must discover, install and configure disconnected launchers, clipboard apps, capture editors, desktop extensions, media utilities and monitoring tools. Each has its own shortcuts, histories, permissions, UI and update policy. Windows and macOS also have fragmented tools, but their OS integration and polished utility ecosystems provide useful design benchmarks.

## Mission

Make everyday desktop workflows effortless with a single installation, cohesive UI, consistent keyboard access, shared local history and interoperable utilities. The project is not a replacement operating system, desktop shell, full nonlinear editor, collaborative Notion clone or cloud AI subscription.

## Established requirements

Standalone native application; no GNOME extension dependency (an optional companion extension may add GNOME-only capabilities, [ADR 0004](adr/0004-gnome-companion-extension.md)); Linux first; possible Windows and macOS releases later; fully open source and completely free. Initial Ubuntu GNOME Wayland is a proposed first test target based on the current desktop. KDE and X11 are separate capabilities, not interchangeable Linux targets.

## Audience

Developers, designers, students, creators, Linux newcomers migrating from other systems and keyboard-driven users. No requirement for technical knowledge to use capture, notes or media tools. Power users can configure scripts and shortcuts explicitly.

## Core experience

A command palette is the primary entry point, dashboard is the configuration center, and small native utility windows are the work surfaces. A single command registry makes actions available from shortcuts, palette, app navigation, contextual actions and automation. Every created artifact can be opened in compatible modules: clipboard image → annotation → OCR → note → export; screen recording → subtitle → trim → compressed shareable file; download → conversion → library. No forced account, paywall, advertising or cloud service. Network access is needed only for selected features such as downloading media, models or updates.

## Success measures (targets, not results)

- Time from shortcut to usable palette; capture-to-copy and note-to-save task completion time.
- Idle resident memory/CPU; crash-free sessions; successful media jobs and cancellation; accessibility coverage.
- Percentage of utilities usable without internet and without special permissions; capability matrix accuracy.
- Fewer independent installs per common workflow, not raw feature count.

## Scope philosophy

Breadth comes after depth: P0 commands, clipboard where supported, capture/edit/OCR, notes, color picking and Awake; then media and workspace utilities. Never weaken OS security or sell a workaround as universal support. Use open standards and open file formats; modules can be disabled. Desktop integration is an adapter, not a product-wide dependency.

## Smart Files

Daylayer can make local files easier to find and organize through reversible deterministic rules, optional local content analysis, searchable evidence and shared capture/download workflows. This is a first-class part of the file utilities ecosystem, not a separate paid product. No whole-home scanning or unattended AI edits by default.
