# MED — Image, video, audio and PDF toolkit

**Status:** On 2027-01-01 the image editor and the video editor got the approved layout, with **Use in…** and projects with names; tried in a private GNOME, see [progress](../09-progress.md). The same day the file tools and the video editor became windows of their own, and a file is shown with only the tools that fit it; tried in a private GNOME. Tools for videos, sounds, pictures and PDFs were built on 2026-12-23 ([ADR 0043](../adr/0043-one-media-app.md)); see [progress](../09-progress.md) for what was tested. Started as palette file tools (convert and resize pictures, video to MP4, GIF or MP3, join PDFs); video and PDF not tested. **More references:** [UNFCK](https://unfck.site/). **References:** Jellykit, HandBrake, ShareX, ImageMagick-style tools. See [competitors](../03-competitors.md) for source links.

Small focused tools with common drag/drop batch queue and export.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| MED-001 | P1 | Image compression |
| MED-002 | P1 | resize by dimensions/percentage |
| MED-003 | P1 | crop/rotate/flip |
| MED-004 | P1 | PNG/JPEG/WebP/GIF/BMP/SVG conversion where supported |
| MED-005 | P1 | batch processing |
| MED-006 | P1 | remove EXIF |
| MED-007 | P1 | watermark |
| MED-008 | P1 | image-to-PDF/PDF-to-image |
| MED-009 | P1 | video compression |
| MED-010 | P1 | resize/crop/rotate |
| MED-011 | P1 | container/codec conversion |
| MED-012 | P1 | extract audio |
| MED-013 | P1 | merge videos |
| MED-014 | P1 | video-to-GIF |
| MED-015 | P1 | extract frames/thumbnails |
| MED-016 | P1 | audio conversion |
| MED-017 | P1 | normalize audio |
| MED-018 | P1 | trim audio/video |
| MED-019 | P1 | inspect media metadata |
| MED-020 | P1 | remove audio |
| MED-021 | P1 | audio join |
| MED-022 | P1 | playback speed |
| MED-023 | P1 | subtitle extraction |
| MED-024 | P1 | output presets and size estimate |
| MED-025 | P2 | Background removal |
| MED-026 | P2 | image upscaling |
| MED-027 | P2 | contact sheets |
| MED-028 | P2 | animated image tools |
| MED-029 | P2 | advanced audio fades, silence removal, stereo/mono, waveform/spectrogram |
| MED-030 | P2 | PDF merge/split/compress where dependency approved |
| MED-031 | P2 | target bitrate/size advanced |
| MED-032 | P2 | batch rename output |
| MED-033 | P2 | reusable recipes |
| MED-034 | P1 | join pictures side by side or top to bottom into one |
| MED-035 | P2 | HEIC and TIFF conversion where the codec and its license allow |

## User experience and implementation

libvips for images, FFmpeg/ffprobe worker for audio/video, PDF backend after license audit. Validate supported codec/format at runtime; do not promise lossless conversion or exact compressed size. Use streaming IO, bounded thumbnails, per-item statuses, output collision handling, safe SVG decode (no external resources). AI segmentation/upscale only optional model.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Batch convert mixed input types; preserve originals; cancel and retry one job; invalid media fails safely; show estimated vs actual size and metadata; output formats match user choice; no network during local operations.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
