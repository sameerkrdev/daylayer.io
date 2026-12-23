# Engineering standards

The standard every change aims for. While the project is young, only the CI checks are enforced; reviewers point out the rest and the rules will be enforced more strictly as the project grows. The C++/Qt stack is accepted in [ADR 0001](adr/0001-stack.md); these rules apply from the first line of code.

## General

- Smallest complete change. No speculative options, abstractions or code "for later".
- Reuse the shared command registry, jobs, artifacts, settings and capability system; never build a parallel one inside a module.
- Every user-visible action is a registered command with a stable ID; shortcuts, palette, CLI and automation all go through it.
- Fail honestly: a missing capability or denied permission is shown to the user with a recovery hint, never silently ignored or faked.
- No feature is "done" until it meets the definition of done in [08-roadmap](08-roadmap.md).

## C++

- C++20, moving to C++23 when the supported compilers allow. Qt 6, minimum 6.10.
- Format with `clang-format` using [.clang-format](../.clang-format). Lint with `clang-tidy` using [.clang-tidy](../.clang-tidy); every warning is an error.
- Compile with `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Werror`. Debug and CI builds also run with AddressSanitizer and UndefinedBehaviorSanitizer.
- Names: `CamelCase` types, `camelBack` functions and variables, `m_` private members, `kCamelCase` constants, `lower_case` namespaces, file names `snake_case.cpp` / `snake_case.h`.
- Ownership: RAII and `std::unique_ptr`; Qt parent ownership for `QObject` trees. No raw `new` without an owner. No `delete` outside RAII types.
- Errors: return typed results (`ActionResult` or `std::expected` style) across module and IPC boundaries. Exceptions never cross a module, thread or IPC boundary.
- No global mutable state. No blocking work on the UI thread; long work is a `Job` run on a core thread or in a worker process.
- External programs run with an argv array (`QProcess::start(program, args)`), never through a shell or string concatenation.
- Validate every request from the CLI, helpers and extensions at the core boundary against its schema. Never trust caller-supplied permission flags.

## QML

- Format with `qmlformat`, lint with `qmllint`; CI fails on warnings.
- QML is presentation only. Business logic lives in C++ models and services.
- Every interactive item has an accessible name and role, is reachable by keyboard, and shows visible focus.
- Use design tokens from `ui/tokens`; no hard-coded colours, sizes or fonts.
- One copy of each UI piece. A control or block needed in a second place moves to `app/qml/controls/` or a shared feature folder such as `app/qml/markup/`, and both places use it. Folder layout and rules: [app/qml/README.md](../app/qml/README.md).

## Shell scripts

- `#!/usr/bin/env bash`, `set -euo pipefail`, SPDX header, must pass `shellcheck` (CI enforces).
- Quote every expansion. No `eval`.

## Tests

- New logic (a branch, parser, loop, file operation, permission check) ships with a unit test in the same pull request.
- Bug fixes start with a failing test that reproduces the bug.
- Tests are deterministic: no real network, no sleeps for timing, temporary directories only, fixtures in `tests/fixtures`.
- Platform behaviour (portals, clipboard, shortcuts) gets an integration test or a recorded manual test result in the pull request with OS, desktop and session versions.

## Security and privacy

Follow [10-security-governance](10-security-governance.md). In code that means:

- Never log clipboard text, captured content, file contents, tokens or full home paths.
- Destructive file actions: preview, no overwrite by default, journal, undo, move to trash instead of delete.
- No network access except in features the user explicitly invoked. No telemetry.
- No root, no shell extensions, no global input hooks, no private compositor APIs.

## Dependencies

- Add a dependency only when it removes substantial code or risk. Justify it in the pull request with its license, maintenance status and size.
- License must be compatible with GPL-3.0-or-later. Record it in [07-tech-libraries](07-tech-libraries.md) and in the third-party notices.
- Pin versions. Actions in `.github/workflows` are pinned to a full commit SHA.

## Documentation

- Behaviour and docs change in the same pull request.
- Status is honest: a feature is "Not started", "In progress", "Implemented (untested on X)" or "Verified on <platform>". Never claim support that has not been tested.
- Feature IDs (`CMD-001`, ...) are stable. Do not renumber; mark removed items as dropped.
- Dates are absolute (`2026-12-10`). Links are relative inside the repo.
- Architecture changes need an ADR in [adr/](adr/README.md).
- Markdown must pass `npx markdownlint-cli2` with the repository configuration.

## Versioning and releases

- [Semantic Versioning](https://semver.org/). Tags are `vMAJOR.MINOR.PATCH`, created only by the maintainer from `main`.
- [CHANGELOG.md](../CHANGELOG.md) lists verified user-visible changes only.
- Releases ship source, checksums, an SBOM and third-party notices.

## Local checks before a pull request

```sh
npx --yes markdownlint-cli2@0.24.2
shellcheck scripts/*.sh .githooks/*
scripts/test-lint-commit-msg.sh
scripts/check-code.sh   # clang-format, qmlformat, debug build with sanitizers, unit tests, qmllint, clang-tidy
```

Build tools on Ubuntu 26.04: `cmake ninja-build g++ qt6-base-dev qt6-declarative-dev qt6-declarative-dev-tools qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtqml-workerscript clang-format clang-tidy shellcheck libssl-dev libqt6sql6-sqlite qt6-image-formats-plugins`. The `debug` preset builds with sanitizers; use `release` for measurements:

```sh
cmake --preset release && cmake --build --preset release
build/release/app/daylayer --bench 50
```

The global shortcut needs the `.desktop` file installed, because GNOME only accepts registered app IDs. For a local install to `~/.local`, configure with that prefix so the file points at the right binary:

```sh
cmake --preset release -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build --preset release && cmake --install build/release
~/.local/bin/daylayer
```
