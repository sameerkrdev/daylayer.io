# 0010 — Community extension store

- **Status:** Accepted
- **Date:** 2026-12-11
- **Deciders:** @sameerkrdev

## Context

The maintainer wants a Raycast-like ecosystem: people build a tool, publish it, and everyone can install it from the palette. [ADR 0005](0005-extension-model.md) already decides how an extension runs: a separate program that speaks JSON over stdin and stdout, with a manifest, and pages drawn by Daylayer. This ADR decides how extensions are published, reviewed and installed. The comparison of other stores is in [18-launcher-research](../18-launcher-research.md#how-other-stores-work).

## Options

- **A. One public repository with the source of every extension**, reviewed in pull requests and built by CI (Raycast, Vicinae).
- **B. A public index of links**; authors keep and build extensions in their own repositories (Flow Launcher).
- **C. No store.** Users download files by hand.

## Decision

Option A. With B, the code that users download need not be the code that was reviewed. With A, what is reviewed is what is built. It also needs no server: GitHub hosts the source, the builds and the index.

### Publishing

1. The author adds a folder `extensions/<id>/` to the public extensions repository and opens a pull request. It holds `daylayer.json`, `LICENSE`, the source, `README.md` and up to six pictures.
2. CI checks the manifest, the license, the size, the ID and that the pull request touches one extension only. It runs nothing of the extension, and a pull request from a fork gets no secrets.
3. A maintainer reviews the code against the [rules](#rules). A change to an existing extension also needs the approval of one of its owners, listed in its manifest.
4. After the merge, CI packs every folder, computes the SHA-256 and signs the index. The files are served from one address.

### Installing

- The palette command "Extension store" downloads the index **when the user opens it**, not in the background.
- Before it installs anything, it shows the author, the license, the permissions and a link to the source.
- It checks the index signature and the SHA-256, then unpacks into `~/.local/share/daylayer/extensions/<id>/`.
- Updates are listed in the store page and installed on request. An update that asks for more permissions says so.
- An index entry can be marked as withdrawn. Daylayer then turns that extension off the next time it reads the index and says why.

### Rules

- Source code in the repository, under an OSI-approved license compatible with GPL-3.0-or-later. No obfuscated code, and no binary without its source and build.
- No root, no synthetic input, no reading of other apps' data that the permissions do not name, no telemetry, no advertising.
- No code downloaded at run time. Every host that it contacts is in the manifest.
- No logos or names that make it look official without permission from their owner.
- One job per extension; improve an existing one rather than copy it.

### Permissions

The manifest lists hosts, links, folders, programs, the clipboard and notifications. They are shown before the installation. [ADR 0034](0034-extension-sandbox.md) says which of them a sandbox enforces and which only the review covers.

### Settled on 2026-12-22

- **Format.** A package is a plain tar that is not compressed, so a small file cannot unpack to a huge one. Only files and folders are allowed: no links, no absolute or hidden paths, no `..`; at most 10 MB and 1,000 files.
- **Signature.** Ed25519 over the exact bytes of the index, checked with OpenSSL's libcrypto before anything in it is read. The public key is a constant in `app/extensions/extension_store.cpp`. It is empty now, and with an empty key nothing is downloaded.
- **Old lists.** The index has a serial number. A list with a lower one than the last is refused, so nobody can hide that an extension was withdrawn.
- **The manifest is in the index.** The user reads the permissions before anything is downloaded, and the manifest in the package must be the same.
- **Installing** swaps the whole folder. A half-done installation is put right at the next start.
- **No compiled code** at first: CI packs what was reviewed and builds nothing.
- **The repository** is prepared in [`store/`](../../store/README.md), with its checks, workflow and review checklist. It is not published, and no key exists.

### Order

| Step | What | Needs |
|---|---|---|
| 1 | Script gallery: reviewed single-file scripts that the palette runs today | The public repository and its CI |
| 2 | The extension protocol and manifest of ADR 0005, with examples | Written ([ADR 0033](0033-extension-protocol.md)), not tested by hand |
| 3 | The store page in the settings | Written; needs the public repository, an address and a signing key |
| 4 | Sandbox | Written ([ADR 0034](0034-extension-sandbox.md)), not tested by hand |
| 5 | Adapter for Raycast extensions | Its own ADR; Vicinae shows that it can work on Linux |

## Consequences

- Maintainers become reviewers. A slow review is the main complaint to expect, so step 1 stays small.
- A signing key has to be kept safe and can be lost.
- The store depends on GitHub. The index is a plain file, so it can move.

## Open questions for the maintainer

- The repository's name, for example `daylayer-extensions`.
- Whether step 1 is part of version 1 or comes after it.
- Who reviews besides the maintainer.
