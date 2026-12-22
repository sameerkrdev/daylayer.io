# 0034 — A sandbox for extensions

- **Status:** Accepted
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

[ADR 0010](0010-community-extension-store.md) wanted permissions to be shown first and enforced later, after a prototype. An extension from a store is code of a stranger that runs as the user. On 2026-12-22 the arguments below were tried by hand with bubblewrap 0.11.1 on one Ubuntu computer: a Python program started, and saw only the system's folders and an empty home folder. Later that day Daylayer's own code ran a program that tried 18 ways out, with and without a network; none gave it anything it was not granted.

## Options

- **A. No sandbox**, only review. Raycast does this.
- **B. bubblewrap**, the program behind Flatpak. No root, installed on most desktops.
- **C. Landlock and seccomp in Daylayer itself.** No extra program, but much code that has to be right.

## Decision

Option B, as an optional program that Daylayer starts with a list of arguments.

| Part | In the sandbox |
|---|---|
| Files | `/usr` and a few files of `/etc` to read, an empty `/tmp` and home folder, the extension's own folder to read, its data folder to write |
| Folders named in the manifest | To read, or to write if it says so. Never the home folder itself, a hidden folder or another place than the home folder and mounted drives. Links are followed and checked again |
| Network | None, unless the manifest names a host |
| Other programs of the user | Not visible: own process, IPC and user namespaces |
| Desktop | No session bus, no Wayland, no `/run`; a few plain environment variables |
| Terminal | A session of its own |

**What it does not do.** These are written where the user reads them:

- **Hosts are not filtered.** bubblewrap can only give the whole network or none. An extension that names one host can reach every address, services on this computer, and sockets without a file, such as the one of an X server that offers it. Reviewers check the hosts.
- **Programs are not limited.** All of `/usr` can run inside the box. The list in the manifest is for the reader.
- **No limit on memory or processor time, and no seccomp filter.** A bug in the kernel could be used to get out.

**Without bubblewrap** (missing, or the system forbids user namespaces) an extension does not start. The user can allow one extension, one version at a time, after a warning that its program can then do everything the user can. A folder that is being developed is remembered by its path.

## Consequences

- bubblewrap is a new optional program ([libraries](../07-tech-libraries.md)). Packages should recommend it.
- Programs in the home folder, such as Node from nvm, are not found. Extensions use the system's.
- A filter for hosts would need a proxy that Daylayer runs. That is a later ADR.
