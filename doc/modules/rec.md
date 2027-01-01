# REC — Screen recording and quick video editor

**Status:** REC-022 (subtitles from speech, with Whisper on this computer) was written on 2027-01-01; not tested with a real voice. A video editor with a timeline (REC-012 to REC-018, REC-027, in part) was built on 2026-12-23, with tracks and previews in the timeline ([ADR 0043](../adr/0043-one-media-app.md)). In progress (2026-12-11): recording of an area, a screen, a workspace, all screens or windows (REC-001, REC-002) to MP4 through the ScreenCast portal and the `daylayer-recorder` helper ([ADR 0007](../adr/0007-capture-and-recording-engine.md)). The helper was measured with a test script. The recording toolbar (2026-12-11) has pause and resume (REC-006), stop (REC-007), a timer (REC-008) and drawing on the screen with the screenshot markup tools; it starts at a position chosen in Settings, can be vertical and can be dragged. On GNOME Wayland it runs as an X11 client so that it stays above other windows ([ADR 0008](../adr/0008-recording-toolbar-x11.md)). Drawings can disappear after a set time (checked offscreen only). The mouse pointer (REC-010) and the toolbar can be left out of videos (checked offscreen only). A scripted run on GNOME 50 recorded, drew, paused and stopped; see [progress](../09-progress.md). Recordings can have the microphone and the computer's sound (REC-003) and the webcam (REC-004, REC-028), with or without a screen (REC-021), a countdown (REC-005), and a chosen quality, frame rate, size and format (REC-009) ([ADR 0011](../adr/0011-webcam-and-sound.md)). These were tested with stand-in devices and screens; not tested by hand. Sounds can be muted while recording and kept on separate tracks (part of REC-030), the webcam shows on the screen, and a GIF can be saved too (REC-011, needs the `ffmpeg` program). The webcam is sized in pixels or percent with a lock for its shape, or by its corners, also while recording (REC-028), and pictures such as a logo go on the video, over or under the webcam (REC-036; 2026-12-12, checked offscreen only). Since 2026-12-20 pictures last for one recording, and a chosen one is taken off with its trash button or Delete (not tested). Editing is not started. **References:** CleanShot X, OBS Studio, ShareX, Snipping Tool, Screen Studio. See [competitors](../03-competitors.md) for source links.

Record demos and edit them in the same workflow, not a full professional NLE.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| REC-001 | P1 | Fullscreen/window recording through consent |
| REC-002 | P1 | region crop on selected stream |
| REC-003 | P1 | mic/system audio where exposed |
| REC-004 | P1 | webcam overlay |
| REC-005 | P1 | recording countdown |
| REC-006 | P1 | pause/resume |
| REC-007 | P1 | stop control |
| REC-008 | P1 | timer |
| REC-009 | P1 | quality/FPS selection |
| REC-010 | P1 | cursor inclusion where backend supports |
| REC-011 | P1 | GIF recording |
| REC-012 | P1 | trim/crop |
| REC-013 | P1 | split/merge |
| REC-014 | P1 | playback speed |
| REC-015 | P1 | remove audio |
| REC-016 | P1 | add audio |
| REC-017 | P1 | volume/fades |
| REC-018 | P1 | export MP4/WebM/GIF |
| REC-019 | P1 | video compression |
| REC-020 | P1 | recording history |
| REC-021 | P1 | audio-only recording |
| REC-022 | P2 | Automatic subtitles with editable transcript and SRT/VTT |
| REC-023 | P2 | manual/automatic zoom keyframes |
| REC-024 | P2 | cursor highlight and smoothing where data available |
| REC-025 | P2 | keyboard visualization limited to explicitly authorized input |
| REC-026 | P2 | blur sensitive regions |
| REC-027 | P2 | transitions |
| REC-028 | P2 | webcam positioning |
| REC-029 | P2 | waveform |
| REC-030 | P2 | multiple tracks |
| REC-031 | P2 | timeline undo |
| REC-032 | P2 | background noise reduction |
| REC-033 | P2 | presets |
| REC-034 | P2 | proxies |
| REC-035 | P2 | recording recovery |
| REC-036 | P1 | pictures on the video (a logo or any image), over or under the webcam |

## User experience and implementation

XDG ScreenCast + PipeWire; encode via FFmpeg or audited native pipeline, bounded queue and CPU fallback. Select audio devices explicitly and show ongoing capture indicator. Capture to recoverable container where possible; non-destructive timeline model referencing source clips; generate FFmpeg filter graph from validated operations; hardware encode optional; no covert input collection.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Record authorized source and stop, cancel source chooser, handle device removal, import and trim, export playable file, source unchanged, timestamps/captions align, display unsupported system audio/cursor capabilities; verify long recording disk handling.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
