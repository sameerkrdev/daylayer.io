# DWN — Media downloader

**Status:** On 2027-01-01 it learned lists: playlists, channels, posts with several things and galleries, with pictures through gallery-dl and, if the user chooses a browser, its sign-in ([ADR 0048](../adr/0048-downloading-everything-on-a-page.md); DWN-015, DWN-017, DWN-020). See [what was tested](../09-progress.md). The same day the downloader got a window and an app entry of its own, with the copied address, the qualities as a list and past downloads; tried with a stand-in for yt-dlp only. A first downloader (one address, as MP4 or MP3, with subtitles) was built on 2026-12-23 ([ADR 0043](../adr/0043-one-media-app.md)). It first looks the address up and lists the qualities, the sound and the preview picture (DWN-002 to DWN-005). Tested once with a real website on 2026-12-23: one public video was looked up and saved. **References:** VideoSucks, yt-dlp, download/convert workflows. See [competitors](../03-competitors.md) for source links.

Local download of content users have permission to save, with immediate editing handoff.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| DWN-001 | P1 | Paste URL |
| DWN-002 | P1 | inspect available formats |
| DWN-003 | P1 | resolution selection |
| DWN-004 | P1 | audio-only |
| DWN-005 | P1 | subtitle/thumbnail/metadata download when provided |
| DWN-006 | P1 | download queue |
| DWN-007 | P1 | progress/speed/ETA when known |
| DWN-008 | P1 | pause where engine supports |
| DWN-009 | P1 | cancel/retry/resume partial when supported |
| DWN-010 | P1 | output folder and naming templates |
| DWN-011 | P1 | MP4/WebM/audio conversion |
| DWN-012 | P1 | completed history |
| DWN-013 | P1 | open file or edit/convert |
| DWN-014 | P1 | supported site list |
| DWN-015 | P2 | Playlist selection and explicit batch approval |
| DWN-016 | P2 | per-site presets |
| DWN-017 | P2 | optional authentication only via user-provided supported method, never silent browser cookie extraction |
| DWN-018 | P2 | schedule/manual clipboard link suggestions |
| DWN-019 | P2 | update extractor independently via verified releases |
| DWN-020 | P1 | Pictures, posts, stories and galleries |

## User experience and implementation

yt-dlp subprocess with structured argv; FFmpeg post-process; sanitize URLs/filenames and prevent traversal; support YouTube, Instagram, TikTok, X, Reddit etc only when upstream works and authorized; site availability changes. No DRM bypass. What needs a sign-in uses that of the browser the user chose, never one by itself. Reject unapproved file URLs and unknown schemes; network action explicit, logs scrub tokens.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Use authorized test media, choose format, cancel and retry, verify output under approved path, show upstream errors accurately, handle missing ffmpeg, no claim that every site or video works.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
