# 0006 — Software rendering for the resident process

- **Status:** Accepted
- **Date:** 2026-12-10
- **Deciders:** @sameerkrdev

## Context

[ADR 0001](0001-stack.md) asked the M0 prototype to confirm the stack against two targets from [07-tech-libraries](../07-tech-libraries.md): warm palette P95 <150 ms and idle app process RSS <50 MiB. Measurements are in [09-progress](../09-progress.md#m0-palette-prototype--2026-12-10).

With Qt Quick's default OpenGL renderer the idle palette process used 158–176 MiB RSS on the test machine (NVIDIA RTX 4050). Most of it is graphics libraries the process keeps mapped while hidden: Mesa's `libLLVM` (43 MiB) and NVIDIA's libraries (38 MiB). Vulkan used more. Show latency was the same with either renderer when measured back to back (P95 about 19–22 ms). Qt's GTK platform theme added another 20 MiB by loading GTK, pango and fontconfig; its only use here was dark-mode detection.

## Options

- **A. Software renderer, Qt's built-in GNOME theme:** idle RSS about 55 MiB, PSS about 40 MiB. No GPU driver in the resident process. Large or animated surfaces would cost CPU.
- **B. Keep OpenGL and measure PSS instead of RSS:** PSS was still 135–147 MiB.
- **C. Keep OpenGL and accept the figure:** gives up the memory target that was a reason for choosing a native stack.

## Decision

Option A. Before creating `QGuiApplication`, the `daylayer` process selects `QSGRendererInterface::Software` and, on GNOME, Qt's built-in `gnome` platform theme. Both apply only when the user has not set `QT_QUICK_BACKEND`, `QSG_RHI_BACKEND` or `QT_QPA_PLATFORMTHEME`, so GPU runs stay possible for comparison.

## Consequences

- The memory target is closer but not met: about 55 MiB RSS against <50 MiB. Qt libraries (about 25 MiB) are now the largest item.
- Qt picks the renderer per process, not per window. Surfaces that need the GPU (screenshot editor canvas, recording timeline, video preview) must run in a helper process ([ADR 0003](0003-process-model.md)) or bring a new ADR.
- Without the GTK theme, Qt reads the colour scheme from the desktop portal after startup. On the test machine it reported dark mode within 1 s; the palette tokens update when it arrives. GTK font settings and GTK file dialogs are not used.
- Not tested: other GPUs, X11, KDE, HiDPI scaling cost of software rendering.
