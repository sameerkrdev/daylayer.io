# 0001 — Native UI and core stack

- **Status:** Accepted
- **Date:** 2026-12-10
- **Deciders:** @sameerkrdev

## Context

Daylayer needs a fast resident palette, many native utility windows, portal and D-Bus integration on Linux, and a path to macOS and Windows later. Evidence is in [15-architecture-research](../15-architecture-research.md). Vicinae (GPL-3.0) is a C++/Qt 6/QML launcher in the same category; KDE Spectacle uses QML; CopyQ, Flameshot and OBS use Qt Widgets. Raycast moved to a webview UI and reports higher memory (about 350–450 MB vs 200–300 MB) and extra accessibility/IME work.

The first test machine (2026-12-10) runs Ubuntu 26.04.1 LTS, GNOME Shell 50.1, Wayland, xdg-desktop-portal 1.21.1, xdg-desktop-portal-gnome 50.0, PipeWire 1.6.2, g++ 15.2, NVIDIA RTX 4050. Ubuntu 26.04 packages Qt 6.10.2 and libportal 0.9.1.

## Options

- **C++20 + Qt 6 Quick/QML:** proven in this category, one UI codebase for three OSes, distro Qt for `.deb`. Memory safety depends on discipline, sanitizers and review.
- **Rust + GTK4/libadwaita:** memory-safe, best GNOME integration, good portal crate (ashpd). Weak macOS/Windows UI story.
- **Rust core + Qt via CXX-Qt:** memory-safe logic and Qt UI, at the cost of two languages and an FFI bridge.
- **Webview (Tauri/Electron):** excluded by the "fully native rendering" requirement.

## Decision

C++20 with Qt 6 Quick/QML, built with CMake and Ninja.

- Minimum Qt is **6.10** so Ubuntu 26.04 distro packages work; newer Qt features (for example 6.12 session management) are optional and runtime-checked.
- XDG portals (GlobalShortcuts, Screenshot, ScreenCast, Inhibit, Background, Notification, Settings) are called directly over QtDBus in a small `platform/linux` adapter. libportal is not used: the distro version (0.9.1) predates GlobalShortcuts support (0.11).
- Screen recording follows OBS's portal + PipeWire approach (restore tokens, DMA-BUF with shared-memory fallback) rather than `QScreenCapture`, which cannot persist portal permission.
- QML is presentation only; logic lives in C++ (see [14-engineering-standards](../14-engineering-standards.md)).

## Consequences

- The configured `.clang-format`, `.clang-tidy`, sanitizer builds and warnings-as-errors become the C++ baseline.
- Portal code is ours to maintain, including timeouts and parent-window handles (Flameshot hit both).
- A Rust component can still be added later behind a process boundary (for example a worker) without changing this decision.
