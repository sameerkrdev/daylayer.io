# Agent instructions

Rules for AI coding agents (Claude Code, Codex, Copilot, Cursor and others) working in this repository. Humans follow [CONTRIBUTING.md](CONTRIBUTING.md); these rules add to it.

## What this project is

Daylayer is a free, open-source (GPL-3.0-or-later), local-first native desktop toolkit for Linux first, macOS and Windows later. Start with [doc/README.md](doc/README.md).

**Current state: M0 prototype.** Only the palette window, the `daylayer toggle` socket and unit tests exist (`app/`, `core/`, `ui/tokens/`, `tests/`); no feature is implemented. Accepted architecture: C++20 + Qt 6 QML ([ADR 0001](doc/adr/0001-stack.md)), one resident app process plus helpers ([ADR 0003](doc/adr/0003-process-model.md)), optional GNOME companion extension ([ADR 0004](doc/adr/0004-gnome-companion-extension.md)), own extension protocol later ([ADR 0005](doc/adr/0005-extension-model.md)), software rendering in the resident process ([ADR 0006](doc/adr/0006-software-rendering.md)). Do not add modules, build targets or dependencies unless the user asks for it explicitly.

## Sources of truth

| Question | File |
|---|---|
| What we are building and why | [doc/01-vision.md](doc/01-vision.md) |
| Features and their IDs | [doc/02-feature-catalog.md](doc/02-feature-catalog.md), [doc/modules/](doc/modules/README.md) |
| What the OS allows | [doc/04-platform-feasibility.md](doc/04-platform-feasibility.md) |
| Processes, IPC, storage | [doc/06-architecture.md](doc/06-architecture.md) |
| Coding rules | [doc/14-engineering-standards.md](doc/14-engineering-standards.md) |
| Security and privacy | [doc/10-security-governance.md](doc/10-security-governance.md) |
| What is done | [doc/09-progress.md](doc/09-progress.md) |
| Decided architecture | [doc/adr/](doc/adr/README.md) |

Decisions marked "user decided" in `doc/09-progress.md` are fixed. Everything marked "proposed" may change, but only through an ADR or the maintainer.

## Hard rules

1. **Never claim something works unless it was run and verified.** Do not mark a feature implemented, tested or supported in docs, commit messages or replies without evidence. Write "not tested" instead.
2. **No platform workarounds that weaken security.** Nothing may require a GNOME Shell extension (only the optional companion in `extensions/gnome-shell/`, per ADR 0004). No root daemons, `/dev/input` reading, private compositor APIs, hidden keyboard hooks or synthetic input. The exceptions are scrolling during a scrolling screenshot, through the RemoteDesktop portal and within the limits of [ADR 0013](doc/adr/0013-scrolling-through-the-portal.md), and typing a picked emoji or clip through GNOME's input method in the companion, within the limits of [ADR 0015](doc/adr/0015-typing-through-the-input-method.md); the same way types an AI answer the user has seen and accepted with Enter ([ADR 0017](doc/adr/0017-ai-providers.md)), and an answer, translation or snippet the user chose ([ADR 0024](doc/adr/0024-typing-answers-and-translations.md)), and dictated text, within the limits of [ADR 0022](doc/adr/0022-local-reading-and-dictation.md), whose unfinished words it may show in the same text box meanwhile, within the limits of [ADR 0047](doc/adr/0047-unfinished-dictation-in-the-text-box.md). The companion may also look for the user's own snippet keywords in the text an app reports to the input method, while the user has that on, within the limits of [ADR 0023](doc/adr/0023-snippet-expansion.md). For what the user just picked in the clipboard history, the emoji picker or the snippets, the companion may press Ctrl+V once where the input method does not reach, within the limits of [ADR 0041](doc/adr/0041-pressing-paste.md), and paste the next clip once each time the user runs "Paste one after another" ([ADR 0046](doc/adr/0046-pasting-one-after-another.md)). While a dictation listens, the companion may take Enter and Escape to finish or cancel it, within the limits of [ADR 0045](doc/adr/0045-keys-while-dictating.md). The companion may put the pointer in the middle of the next screen when the user runs that command, within the limits of [ADR 0042](doc/adr/0042-mouse-tools-in-the-companion.md). The companion may move the items of the top bar, also those of other extensions, into the order the user made, within the limits of [ADR 0049](doc/adr/0049-moving-the-top-bars-items.md). The companion may call unexported methods of GNOME Shell's user interface, within the limits of [ADR 0037](doc/adr/0037-desktops-in-the-companion.md) and [ADR 0038](doc/adr/0038-touchpad-gestures.md). If the OS does not allow it, report the capability as unavailable and use the documented fallback.
3. **No shell interpolation.** Run external programs with an argv array. Never build a command string from user input, file names, URLs or model output.
4. **Never log or commit sensitive data**: clipboard content, captures, tokens, `.env` files, personal paths.
5. **No network calls** in features the user did not explicitly invoke. No telemetry.
6. **Licenses:** do not paste code from incompatible or unknown-license sources. New source files start with `SPDX-License-Identifier: GPL-3.0-or-later`.
7. **Dependencies:** do not add one without asking. If approved, record its license in `doc/07-tech-libraries.md`.
8. **Keep IDs stable.** Never renumber feature IDs (`CMD-001`) or ADRs.

## Features come first

The goal is the behaviour the maintainer decided on, as users know it from Raycast, PowerToys, Windows and macOS. A rule above is not a reason to ship less.

- When rule 2, 3, 7 or 8 stands in the way of that behaviour, do what the feature needs. Take the cleanest way the platform offers (a portal, the companion extension, an input method, a new dependency), write an ADR that names the rule and the exception (as [ADR 0013](doc/adr/0013-scrolling-through-the-portal.md) and [ADR 0015](doc/adr/0015-typing-through-the-input-method.md) do), update the rule, and build it. Tell the maintainer in the reply which rule changed and why.
- Rules 1, 4, 5 and 6 do not bend: honest test claims, no user data in logs or commits, no network calls the user did not start, no code with an incompatible license. They protect users and the project, and no feature needs them broken.
- Where the OS truly allows no way, say so, and build the closest behaviour it allows.

## Working flow

- Read the module spec and the relevant architecture section before changing anything in that area.
- Make the smallest complete change. No unrequested features, options or abstractions.
- Reuse before you write: UI pieces live once in `app/qml/controls/` or a shared feature folder (see [app/qml/README.md](app/qml/README.md)). Never copy a control into a second file.
- Update docs in the same change: module status line, `doc/09-progress.md`, capability table if support changed, `CHANGELOG.md` for user-visible changes.
- Architecture or stack changes: write an ADR from `doc/adr/template.md`; do not just edit `doc/06-architecture.md`.
- Run the local checks before you finish:

  ```sh
  npx --yes markdownlint-cli2@0.24.2
  shellcheck scripts/*.sh .githooks/*
  scripts/test-lint-commit-msg.sh
  scripts/check-code.sh   # clang-format, qmlformat, debug build with sanitizers, unit tests, qmllint, clang-tidy
  ```

## Git

- Commit messages follow Conventional Commits (see CONTRIBUTING.md); `scripts/lint-commit-msg.sh` checks them.
- Do not add a `Signed-off-by` line for the human unless they ask; a sign-off is their own statement.
- Commit or push only when asked. Never force-push `main`, rewrite published history, or change GitHub repository settings.

## Writing style for docs

Plain, short sentences. State limits next to claims. Absolute dates (`2026-12-10`). Relative links inside the repo. Tables for comparisons, not for prose.
