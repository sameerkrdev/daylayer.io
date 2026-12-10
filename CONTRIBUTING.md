# Contributing to Daylayer

Thank you for helping. Daylayer is free, open-source and local-first. Read this file once before your first pull request; it is the contract every change follows.

By taking part you agree to the [Code of Conduct](CODE_OF_CONDUCT.md). Report vulnerabilities privately as described in [SECURITY.md](SECURITY.md).

## Project state

The repository is documentation only. No code exists yet. The first engineering work is milestone M0 (feasibility) in [doc/08-roadmap.md](doc/08-roadmap.md); open tasks are in [doc/09-progress.md](doc/09-progress.md).

## Setup

```sh
git clone git@github.com:sameerkrdev/daylayer.io.git
cd daylayer.io
git config core.hooksPath .githooks   # checks every commit message locally
```

Build instructions will be added when ADR-001 chooses the stack.

## Flow

1. **Start from an issue.** For anything beyond a typo, open or comment on an issue first and wait for a maintainer to agree on the approach. Work nobody agreed to may be closed.
2. **Branch from `main`.** Name it `<type>/<short-topic>`, for example `feat/cmd-calculator` or `docs/clp-retention`. Fork if you lack write access.
3. **Keep the change small.** One logical change per pull request. Split refactors from features.
4. **Commit** following the rules below, every commit signed off.
5. **Open a pull request** using the template. Link the issue and the feature IDs (for example `CMD-004`).
6. **Pass review.** Merging needs green CI and approval from a code owner ([.github/CODEOWNERS](.github/CODEOWNERS)). Reply to every comment; the reviewer resolves threads.
7. **Squash merge.** The maintainer squash-merges with a Conventional Commit title. `main` has linear history and is never force-pushed.

## Commit messages

[Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/), checked by `scripts/lint-commit-msg.sh` in the hook and in CI:

```text
<type>(<scope>): <subject>

<body: why the change is needed, wrapped at 72 characters>

Signed-off-by: Your Name <you@example.org>
```

- **type**: `feat`, `fix`, `docs`, `style`, `refactor`, `perf`, `test`, `build`, `ci`, `chore`, `revert`.
- **scope**: optional, lowercase. Use a module ID (`cmd`, `clp`, `cap`, ...) or an area (`core`, `daemon`, `ipc`, `storage`, `packaging`).
- **subject**: imperative mood, no final period, header at most 72 characters.
- Breaking change: add `!` after the scope and a `BREAKING CHANGE:` footer.
- No `fixup!` or `WIP` commits in a pull request; squash them before review is requested.

## Developer Certificate of Origin

Every commit needs a `Signed-off-by` line (`git commit -s`). It certifies that you wrote the change or have the right to submit it under the project license, as stated in the [Developer Certificate of Origin 1.1](https://developercertificate.org/). Use your real name or a consistent public identity. There is no CLA.

## License of contributions

Daylayer is licensed under [GPL-3.0-or-later](LICENSE). Your contributions are accepted under the same license. Every new source file starts with an SPDX header:

```cpp
// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: <year> Daylayer contributors
```

Do not copy code from projects with incompatible licenses or from proprietary products. Third-party code keeps its own license header and is listed in the notices file.

## Standards

All code, tests and docs follow [doc/14-engineering-standards.md](doc/14-engineering-standards.md). In short: formatted and lint-clean, warnings are errors, new logic has tests, no hidden shell execution, unsupported features are reported honestly, and docs change in the same pull request as the behaviour.

## AI-assisted contributions

You may use AI tools. You must read and understand every line you submit, test it yourself, and say in the pull request which tool you used and for what. The sign-off is yours, not the tool's. Agents working in this repository follow [AGENTS.md](AGENTS.md).

## Decisions

The maintainer makes final decisions for now. Architectural decisions are recorded as ADRs in [doc/adr/](doc/adr/README.md) and anyone may propose one through a pull request. Governance will be revisited when there are several regular maintainers.
