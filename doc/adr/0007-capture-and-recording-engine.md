# 0007 — Capture UI and recording engine

- **Status:** Accepted
- **Date:** 2026-12-10
- **Deciders:** @sameerkrdev

## Context

CAP and REC need Daylayer's own capture UI (Snipping Tool style: frozen screen, selection with handles, toolbar with quick markup, recording toolbar), not the desktop's built-in screenshot UI. The research is in [17-capture-research](../17-capture-research.md).

On GNOME 50 the frozen frame comes from the Screenshot portal without GNOME's UI once the user has allowed it, and recording frames come from the ScreenCast portal through PipeWire. Neither portal gives a region option, so Daylayer crops.

Recording needs an encoder. Measured on the test machine (Ubuntu 26.04, GNOME 50.1, RTX 4050, 1080p60 moving content, 20 s each, see [09-progress](../09-progress.md)):

| Pipeline | CPU (% of one core) | Encoder PSS avg | Frames/s |
|---|---|---|---|
| GStreamer `pipewiresrc` → NVENC (BGRx in) | 16 | 152 MiB | 59.7 |
| GStreamer → x264 veryfast | 249 | 1294 MiB | 58.2 |
| FFmpeg NVENC, raw frames piped in | 54 | 327 MiB | 63.5 (timestamps from the pipe) |
| FFmpeg x264, raw frames piped in | 228 | 702 MiB | 58.6 |

## Options

- **A. GStreamer records, FFmpeg CLI edits and exports.** Least code; editor preview and export use different engines.
- **B. FFmpeg libraries only.** Daylayer's own PipeWire consumer (as OBS does) feeds libavcodec/libavformat; the editor generates libavfilter graphs. Most code, most control: frame timestamps, cursor metadata for later zoom and cursor effects, one engine for recording, preview and export.
- **C. GStreamer records and GStreamer Editing Services edits.** Preview equals export; weaker GIF output and a less used editing engine.
- Rejected: Qt Multimedia (no screen choice on Wayland, no crop, no editing); embedding libobs (large, not designed for embedding); GPU Screen Recorder style KMS capture (needs a root-capable helper, against hard rule 2).

## Decision

Option B, chosen by the maintainer on 2026-12-10.

- A `daylayer-recorder` helper process ([ADR 0003](0003-process-model.md)) reads the ScreenCast PipeWire stream with libpipewire, crops, and encodes with libavcodec: `h264_nvenc` when it opens, otherwise `libx264`. It writes fragmented MP4 so a crash keeps what was recorded. The resident process never loads FFmpeg or GPU encoder libraries.
- The selection overlay and quick markup run in the resident process with the software renderer: they draw one frozen frame plus vector marks. This is the narrow exception to "editor canvases run in a helper" in [ADR 0006](0006-software-rendering.md); the full image and video editors remain helpers.
- New dependencies: libpipewire-0.3 (MIT), FFmpeg libavcodec, libavformat, libavutil, libswscale (LGPL-2.1-or-later as built by Ubuntu; libx264 GPL-2.0-or-later, compatible with GPL-3.0-or-later). Recorded in [07-tech-libraries](../07-tech-libraries.md).

## Consequences

- Daylayer owns stream negotiation, timestamps and muxing, which GStreamer would have provided. The first version reads shared-memory buffers only; DMA-BUF import (zero-copy) is follow-up work.
- Audio, pause and resume, webcam and editing are follow-up work on the same libraries.
- Distribution packages must depend on FFmpeg libraries with H.264 encoders; NVENC needs the NVIDIA driver at runtime and is optional.
- Not tested: AMD/Intel (VA-API), KDE, X11, multiple monitors, fractional scaling.
