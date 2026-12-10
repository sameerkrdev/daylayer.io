# Contributing to Daylayer

Thank you for helping. Daylayer is free, open-source and local-first. Read this file once before your first pull request. The rules are deliberately light while the project is young and will tighten as it grows.

By taking part you agree to the [Code of Conduct](CODE_OF_CONDUCT.md). Report vulnerabilities privately as described in [SECURITY.md](SECURITY.md).

## Project state

The repository holds documentation and an M0 (feasibility) prototype: the palette window only, no features. Current work is milestone M0 in [doc/08-roadmap.md](doc/08-roadmap.md); open tasks are in [doc/09-progress.md](doc/09-progress.md).

## Setup

```sh
git clone git@github.com:sameerkrdev/daylayer.io.git
cd daylayer.io
git config core.hooksPath .githooks   # optional: checks commit messages locally
```

Build tools, build commands and local checks are in [engineering standards](doc/14-engineering-standards.md#local-checks-before-a-pull-request) (C++20 + Qt 6.10, see [ADR 0001](doc/adr/0001-stack.md)).

## Flow

1. **Start from an issue** for larger changes, so we can agree on the approach before you spend time on it. Small fixes can go straight to a pull request.
2. **Branch from `main`.** Name it `<type>/<short-topic>`, for example `feat/cmd-calculator` or `docs/clp-retention`. Fork if you lack write access.
3. **Keep the change small.** One logical change per pull request. Split refactors from features.
4. **Commit** following the message format below.
5. **Open a pull request** using the template. Link the issue and the feature IDs (for example `CMD-004`).
6. **Review.** CI must pass. The maintainer ([.github/CODEOWNERS](.github/CODEOWNERS)) reviews and merges, usually as a squash merge with a Conventional Commit title. `main` is never force-pushed.

## Commit messages

[Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/). The squash-merge title must follow it; individual commits should. The optional hook runs `scripts/lint-commit-msg.sh` for you.

```text
<type>(<scope>): <subject>

<body: why the change is needed, wrapped at 72 characters>
```

- **type**: `feat`, `fix`, `docs`, `style`, `refactor`, `perf`, `test`, `build`, `ci`, `chore`, `revert`.
- **scope**: optional, lowercase. Use a module ID (`cmd`, `clp`, `cap`, ...) or an area (`core`, `app`, `ipc`, `storage`, `workers`, `packaging`).
- **subject**: imperative mood, no final period, header at most 72 characters.
- Breaking change: add `!` after the scope and a `BREAKING CHANGE:` footer.

## Developer Certificate of Origin

Signing off commits (`git commit -s`) is encouraged but not yet required. A `Signed-off-by` line certifies that you wrote the change or have the right to submit it under the project license, as stated in the [Developer Certificate of Origin 1.1](https://developercertificate.org/). There is no CLA.

## License of contributions

Daylayer is licensed under [GPL-3.0-or-later](LICENSE). Your contributions are accepted under the same license. Every new source file starts with an SPDX header:

```cpp
// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: <year> Daylayer contributors
```

Do not copy code from projects with incompatible licenses or from proprietary products. Third-party code keeps its own license header and is listed in the notices file.

## Standards

All code, tests and docs follow [doc/14-engineering-standards.md](doc/14-engineering-standards.md). In short: formatted and lint-clean, new logic has tests, no hidden shell execution, unsupported features are reported honestly, and docs change in the same pull request as the behaviour.

## AI-assisted contributions

You may use AI tools. You must read and understand every line you submit, test it yourself, and say in the pull request which tool you used and for what. You are responsible for the change, not the tool. Agents working in this repository follow [AGENTS.md](AGENTS.md).

## Decisions

The maintainer makes final decisions for now. Architectural decisions are recorded as ADRs in [doc/adr/](doc/adr/README.md) and anyone may propose one through a pull request. Governance will be revisited when there are several regular maintainers.
