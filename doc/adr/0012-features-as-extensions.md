# 0012 — Every feature is an extension, few are on at first

- **Status:** Accepted
- **Date:** 2026-12-13
- **Deciders:** @sameerkrdev

## Context

Today every palette feature is on after install: Docker, SSH, ports, developer text tools, AI answers and so on. Screenshot and screen recording have on/off switches in Settings, Dashboard, both on by default. The maintainer wants Daylayer to work like Raycast: a new user gets a small palette with the basic tools, and turns on the rest one by one.

"Extension" here means a Daylayer extension, not a GNOME Shell extension.

## Options

- **A. Keep everything on.** Simple, but a new user gets a long, noisy palette and features they did not ask for.
- **B. Every feature is an extension; a small system set is on by default, the rest is off until the user turns it on.** Like Raycast.
- **C. Ship only the system set; download the rest from the store.** Needs the store of [ADR 0010](0010-community-extension-store.md) first, and a network call for a first-party feature.

## Decision

Option B.

- Daylayer is the platform. Each feature, built-in or from the store, is an extension with an ID, a name, an icon, its commands and its settings.
- Built-in extensions ship in the package and are compiled in ([ADR 0005](0005-extension-model.md)). Turning one on needs no download and no network.
- On a new install only the **system** extensions are on: tools for the computer itself.
- The user turns the others on in Settings, Extensions, or from the palette. An extension that is off has no commands in the palette, no shortcut and no background work.
- Store extensions ([ADR 0010](0010-community-extension-store.md)) are installed first and then turned on the same way.

### Proposed first split

The maintainer named settings, the file manager and the clock as system tools, and screenshot, screen recording, Docker, terminal, window tiling, workspaces and clipboard as off by default. The rest of this table is a proposal and may change without a new ADR.

| Extension | Covers today | On at first |
|---|---|---|
| Apps | Start, uninstall, open with | Yes |
| Files | Files and folders, paths, recent files, preview | Yes |
| System settings | Pages of the system settings | Yes |
| System commands | Lock, sleep, power, sound, dark mode, media, Wi-Fi, Bluetooth, sound devices | Yes |
| Calculator and clock | Calculator, units, number bases, dates, time zones | Yes |
| Daylayer settings | The settings window | Yes, cannot be turned off |
| Screenshot | CAP | No |
| Screen recording | REC | No |
| Docker | Containers | No |
| Terminal | `>` commands, SSH hosts, scripts | No |
| Developer tools | Ports, processes, services, Git projects, JSON, JWT, Base64, hashes, text changes | No |
| Clipboard | Clipboard history (CLP) | No |
| Windows | Switch, move and tile windows (WRK) | No |
| Web | Web search, quick links, bookmarks, currency, weather, word meanings | No |
| AI | AI answers | No |
| Everyday tools | Emoji, snippets, timers, reminders, keep awake, focus time, to-do list, notes, QR codes, passwords | No |
| Notes | Notes in a window of their own (NOT-050 to NOT-067), added 2026-12-22 | No |

## Consequences

- The palette is short on day one. Users must find the Extensions page to get more, so the palette needs a "Turn on an extension" entry and a hint when a search would match a feature that is off.
- Screenshot and screen recording change from on to off by default. No version has been released, so no user loses them; testers who never touched the switch will see them off.
- Each command in the launcher needs an extension ID, so one switch can hide it. This is the `module` field of `CommandDescriptor` in [06-architecture](../06-architecture.md).
- The Dashboard page with its module cards becomes the Extensions page. The palette page keeps its own settings.
- Follow-up: implement the switches and the Extensions page; decide the final split.
