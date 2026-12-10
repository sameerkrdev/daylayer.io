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
- Settings window (palette command "Daylayer settings"): dashboard of modules with on/off switches and shortcuts, theme and accent colour, run at login, and options for the palette, screenshots and recording. Rendered and checked offscreen; not tested by hand.
- Smart Files plan (`doc/16-smart-files.md`): File Florist research and 34 FIL + 6 AI requirements. Specified only, not implemented.
