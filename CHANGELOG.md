# Changelog

All notable changes are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and versions follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html). Only verified, shipped behaviour is listed.

## [Unreleased]

### Added

- Product, architecture and module documentation.
- Architecture decisions: C++20 + Qt 6 QML, one resident app process plus helpers, optional GNOME companion extension, own extension protocol (ADRs 0001, 0003–0005) and the research behind them.
- Open-source project files: license, contribution guide, code of conduct, security policy, engineering standards, CI checks and agent instructions.
- Command palette prototype bound to Ctrl+Alt+Space through the GlobalShortcuts portal.
- Screenshot overlay (Ctrl+Alt+S): frozen screen, rectangle, freeform and full-screen areas, markup tools, object editing, copy to clipboard and save to `~/Pictures/Screenshots`. Hand-tested on GNOME 50: opening, area selection, pen; the rest is not tested.
- Area recording (Ctrl+Alt+R) to MP4 with the `daylayer-recorder` helper (PipeWire and FFmpeg, NVENC or x264). The helper is measured; recording started from the overlay is not tested.
- Screenshot steps: numbers, letters (A, B … Z, AA) or plain dots, each with an optional text label beside it (type it as soon as the step is placed, or double-click the step later). Checked offscreen in the editor and in the saved PNG.
- Recording toolbar: pause and resume (paused time is left out of the video), drawing on the screen with the screenshot markup tools, a start position chosen in Settings, and a grip to drag it. Checked with a scripted recording on GNOME 50; not tested by hand.
- Disappearing drawings while recording: a disappearing pen, and a Disappear switch for nine other tools, with the time set on the toolbar or in Settings. The recording toolbar can be vertical. Checked offscreen; not tested by hand.
- Markup toolbars show the current tool's options in one aligned row, or in one narrow column beside the tools when vertical.
- The recording toolbar closes half a second after Stop, in the shape and place it has. Only a failed recording leaves a message.
- The recording toolbar stays above other windows on GNOME Wayland, by running as an X11 client. Always-on-top was checked on GNOME 50 with test windows; a whole recording is not tested by hand.
- Drawing tools have one-key shortcuts (L for line, A for arrow and so on) in the screenshot overlay, the image editor and while drawing on a recording. Change them in Settings, General. Checked offscreen; not tested by hand.
- Markup layers: bring a mark to the front or forward, or send it backward or to the back, with the Layer button of a selected mark or Ctrl+] and Ctrl+[ (with Shift: all the way). A mark now covers the ones before it whatever their kinds, on screen and in the saved image; before, text was always above shapes, and shapes above blur and images. Checked offscreen; not tested by hand.
- The mouse pointer shows what a drag will do: resize arrows on the capture area and on marks (following a turned mark), hands for moving and turning, a text cursor for the text tool. Checked offscreen; not tested by hand.
- Choose what is in a capture, in Settings: the mouse pointer and Daylayer's toolbars, separately for screenshots and videos. With the toolbar left out of videos, it hides when there is no room for it outside the recorded area, and the recording shortcut pauses and shows it. Checked offscreen; not tested by hand.
- Opening Daylayer shows its window with the dashboard; the palette stays on its shortcut. Starting at login shows no window. Checked offscreen; not tested by hand.
- Image editor (palette command "Open an image in the editor", or Edit in the screenshot overlay): markup, a solid, gradient or picture background, padding, rounded corners, shadow, social-media aspect ratios, and Copy or Save as PNG, JPEG or WebP. Checked offscreen; not tested by hand.
- Code screenshots (palette command "Code screenshot"): code with a title, 16 languages and six light and dark themes, framed and exported like any image. Uses KSyntaxHighlighting. Checked offscreen; not tested by hand.
- Screenshot overlay Frame button: captures go out on the chosen background with padding, corners and shadow. Checked offscreen; not tested by hand.
- Settings window (palette command "Daylayer settings"): dashboard of modules with on/off switches and shortcuts, theme and accent colour, run at login, and options for the palette, screenshots and recording. Rendered and checked offscreen; not tested by hand.
- Smart Files plan (`doc/16-smart-files.md`): File Florist research and 34 FIL + 6 AI requirements. Specified only, not implemented.
