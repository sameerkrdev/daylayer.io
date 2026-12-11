# 0011 — Webcam and sound in recordings

- **Status:** Proposed (built; waiting for the maintainer)
- **Date:** 2026-12-11
- **Deciders:** @sameerkrdev

## Context

Recordings should be able to have the webcam, the microphone and the computer's sound (REC-003, REC-004, REC-021, REC-028). [ADR 0007](0007-capture-and-recording-engine.md) covers screens only.

## Options

- **A. The Camera portal for the webcam, PipeWire for sound.** The desktop asks once for the camera. The portal has no microphone or computer sound, so those need PipeWire in any case.
- **B. PipeWire for all three.** One way for all devices, with a list of them to choose from. The desktop does not ask: Daylayer is not sandboxed, so like any program of the user it may open them.
- **C. Qt Multimedia.** Another large dependency in the app.

## Decision

Option B, in `daylayer-recorder`, with the libraries it already uses.

- Webcam, microphone and computer sound are off until the user turns each one on. Daylayer remembers the choice.
- The webcam is on only while its picture shows on the capture screen and while it is recorded. Looking for devices does not turn any on.
- The toolbar shows during every recording, unless the user left it out of videos. The recorder ends when Daylayer ends.
- If a chosen device does not start, nothing is recorded and a message says which one. A recording without its sound would be found out too late.
- The microphone and the computer's sound are mixed into one track, which is the one that players play. If the user asks for it, each also gets its own track.
- While recording, the toolbar shows the webcam on the screen. It lies under the recorder's own picture of it, so it is not in the video twice. The toolbar's `mute` and `webcam` lines go on to the recorder's stdin. This adds to the protocol of [ADR 0008](0008-recording-toolbar-x11.md).
- A workspace is recorded as its screen. While another one shows, the recording goes on, but the video keeps the last picture of the recorded one; sound and webcam go on (user decided 2026-12-12; it paused before). The toolbar compares two standard X11 properties (EWMH): the desktop's `_NET_CURRENT_DESKTOP` and its own window's `_NET_WM_DESKTOP`. If it cannot read them, the picture stays still: another workspace must not get into the video by mistake. The toolbar says `hide on` and `hide off` to the recorder. This needs no extension and no private interface.
- A window's shadow is cut off: GNOME sends the window's transparency.
- The webcam's width and height are both parts of the video's width: `--webcam-place X,Y,W,H,shape`, with the place in thousandths and the size in 10000ths. The `webcam` line takes the same four numbers. A different shape trims the camera's picture; it is not stretched.
- Pictures on the video (REC-036) are made by the app, which reads PNG, JPEG, SVG and the other formats Qt reads, at most 2048 pixels a side. It writes each as raw BGRA (two 32-bit sides, then the pixels) into a private temporary folder, removed when the recording ends, and passes `--layer X,Y,W,H,FILE` for each, from the bottom up, and `--webcam-layer N` for how many lie under the webcam. So the recorder reads no image formats. A picture it cannot read ends it with exit code 13. Pictures stay where they were placed; only the webcam can be changed while recording.

## Consequences

- If Daylayer is packaged in a sandbox (Flatpak), the webcam must go through the Camera portal. That needs a new ADR.
- The toolbar notices a change up to about 0.1 s late, so for a workspace the recorder uses every picture 0.2 s late. That keeps 0.2 s of raw pictures in memory: about 100 MB at 1080p and 400 MB at 4K, at 60 a second.
- A touchpad swipe to another workspace is in the video while it lasts: GNOME tells which workspace shows only when the swipe ends. So the picture that stays is one from at least a second before.
- The computer's sound is one mix: sounds of apps on other workspaces are in the recording too.
- The webcam is read twice while it shows on the screen.
- The recorder blends pictures one pixel at a time. A logo costs nothing measured; half-transparent pictures over most of a 1080p video at 60 a second dropped about a fifth of the frames (release build, 2026-12-12).
- The desktop's own permission switches for camera and microphone apply to sandboxed apps only, so they do not stop Daylayer.
