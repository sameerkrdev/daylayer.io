# Daylayer documentation

Research snapshot: 2026-12-10. All implementation decisions are proposals unless stated as user-established. Sources describe upstream capabilities, not tests of Daylayer.

| Document | Purpose |
|---|---|
| [01-vision](01-vision.md) | Brand, aim, audience, principles, ecosystem |
| [02-feature-catalog](02-feature-catalog.md) | Complete product feature inventory with stable module IDs and priorities |
| [03-competitors](03-competitors.md) | Research, competitor workflows, feature comparisons and improvements |
| [04-platform-feasibility](04-platform-feasibility.md) | Linux Wayland/X11, compositor limitations and fallbacks |
| [05-design-system](05-design-system.md) | Look, feel, screens, interactions, accessibility |
| [06-architecture](06-architecture.md) | Processes, IPC, storage, module contracts, flows |
| [07-tech-libraries](07-tech-libraries.md) | Stack, dependency choices, licenses, distribution |
| [08-roadmap](08-roadmap.md) | Milestones, scope, acceptance and testing |
| [09-progress](09-progress.md) | Honest implementation status, decision log and outstanding work |
| [10-security-governance](10-security-governance.md) | Threat model, privacy, open-source policy, maintenance |
| [11-sources](11-sources.md) | Primary links and research limitations |
| [12-shortcuts-automation](12-shortcuts-automation.md) | Shortcut registry, gestures and workflow contracts |
| [13-reference-workflows](13-reference-workflows.md) | End-to-end experience and acceptance scenarios |
| [14-engineering-standards](14-engineering-standards.md) | Coding, testing, dependency and documentation rules |
| [15-architecture-research](15-architecture-research.md) | How comparable products are built; Linux platform facts |
| [16-smart-files](16-smart-files.md) | File Florist research and expanded Smart Files requirements, implementation and phases |
| [17-capture-research](17-capture-research.md) | How capture tools build their own screenshot and recording UI; per-platform capture plan |
| [18-launcher-research](18-launcher-research.md) | Raycast, Alfred and Paletro feature by feature; how extension stores work |
| [19-documentation-site](19-documentation-site.md) | The public documentation site in `site/`, and how to publish it |
| [20-clevershot-research](20-clevershot-research.md) | Clevershot feature by feature, and which Daylayer feature plans each one |
| [21-raycast-parity](21-raycast-parity.md) | Raycast manual, all core and AI features, with Daylayer's status for each; the backlog for matching Raycast |
| [22-raycast-videos](22-raycast-videos.md) | What 13 Raycast videos show: screens, sizes, motion and user flows |
| [23-not-possible](23-not-possible.md) | What Raycast has and Daylayer does not, why, and what to use instead |
| [adr/](adr/README.md) | Architecture decision records |

Module-specific specifications are in [modules/](modules/README.md). IDs in the catalog map to these files. P0 is first public release intent, P1 follow-up, P2 advanced/later. A priority is not a promise of OS support. No feature is considered shipped until tested on the stated platform.
