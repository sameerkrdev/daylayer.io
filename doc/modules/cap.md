# CAP — Screenshot and image annotation studio

**Status:** The image editor got the approved layout on 2027-01-01, with a list of the marks; tried in a private GNOME. Since 2027-01-01 the screenshot shortcut also works over GNOME's menus, and over its dialogs it saves the whole screen; tried in a private GNOME. The card after a saved screenshot (CAP-019 and parts of CAP-045: copy, edit, folder, trash) was built on 2026-12-27, see [progress](../09-progress.md). The pixel ruler (CAP-030) was built on 2026-12-22 and tried in a private GNOME. CAP-060 to CAP-062 were built on 2026-12-22: unit tests pass, not tested by hand. In progress (2026-12-10): area selection and markup overlay in the resident app, see [progress](../09-progress.md#capture-and-recording-prototype--2026-12-10). Hand-tested on GNOME 50: the overlay opens on Ctrl+Alt+S, area selection, pen. Other tools, the saved PNG and multiple monitors are not tested. Image editor with frame and export (CAP-003, CAP-013 to CAP-018), code screenshots (CAP-027) and a Frame button in the overlay, see [progress](../09-progress.md#image-editor--2026-12-11): checked offscreen only. Scrolling screenshots (CAP-025), see [progress](../09-progress.md#scrolling-screenshots--2026-12-17): checked in a headless GNOME 50, not by hand. Screenshot search (CAP-052) and the palette command "Copy the newest screenshot" (part of CAP-046; no global shortcut for it yet) added on 2026-12-22, unit tested where they have logic, not tested by hand. **References:** CleanShot X, Gradia, Windows Snipping Tool, Flameshot, ShareX, PowerToys Text Extractor. See [competitors](../03-competitors.md) for source links.

Fast capture and beautiful shareable screenshots, no cloud required.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| CAP-001 | P0 | Region/window/fullscreen capture through supported backend |
| CAP-002 | P0 | delayed capture where supported |
| CAP-003 | P0 | import image |
| CAP-004 | P0 | crop |
| CAP-005 | P0 | arrows |
| CAP-006 | P0 | rectangle/ellipse |
| CAP-007 | P0 | text |
| CAP-008 | P0 | highlight |
| CAP-009 | P0 | numbered steps |
| CAP-010 | P0 | freehand |
| CAP-011 | P0 | blur/pixelate/solid redact |
| CAP-012 | P0 | undo/redo |
| CAP-013 | P0 | background solid/gradient |
| CAP-014 | P0 | padding |
| CAP-015 | P0 | rounded corners |
| CAP-016 | P0 | shadow |
| CAP-017 | P0 | PNG/JPEG/WebP export |
| CAP-018 | P0 | copy/save |
| CAP-019 | P0 | quick preview |
| CAP-020 | P0 | OCR text extraction |
| CAP-021 | P0 | screenshot library |
| CAP-022 | P0 | color sampling |
| CAP-023 | P1 | Multi-monitor and mixed DPI capture |
| CAP-024 | P1 | repeat last area where supported |
| CAP-025 | P1 | scrolling capture/manual stitching |
| CAP-026 | P1 | pin to screen where supported |
| CAP-027 | P1 | code screenshots |
| CAP-028 | P1 | QR detection |
| CAP-029 | P1 | presets |
| CAP-030 | P1 | pixel ruler |
| CAP-031 | P1 | editable projects |
| CAP-032 | P1 | metadata stripping |
| CAP-033 | P1 | batch exports |
| CAP-034 | P1 | preview drag/drop |
| CAP-035 | P1 | history search by OCR |
| CAP-036 | P1 | image layer transforms |
| CAP-037 | P1 | transparent output |
| CAP-038 | P1 | watermark |
| CAP-039 | P1 | magnifier |
| CAP-040 | P2 | AI redaction suggestions |
| CAP-041 | P2 | background removal |
| CAP-042 | P2 | smart names/tags |
| CAP-043 | P2 | global zoom/drawing conditional |
| CAP-044 | P2 | auto-tidy rules and duplicate suggestions |
| CAP-045 | P1 | card after each screenshot: copy, copy and delete (to the Trash), copy text, edit, rename, pin, drag into an app |
| CAP-046 | P1 | shortcut that copies the newest screenshot |
| CAP-047 | P1 | include screenshots taken with other apps, from folders the user picks |
| CAP-048 | P1 | highlights that snap to words (needs CAP-020) |
| CAP-049 | P2 | hide private information in everything Daylayer copies; off by default (needs CAP-020) |
| CAP-050 | P2 | bug report from a screenshot for GitHub, Linear or Slack, sent only by the user |
| CAP-051 | P1 | screenshot search that forgives typing mistakes, marks matches on the picture and finds similar ones (needs CAP-035) |
| CAP-052 | P1 | "Screenshots and recordings" page: a grid, newest first, `date:` and `name:` filters, copy the picture, open, show in folder, move to the Trash |
| CAP-060 | P2 | screenshots older than 7, 30 or 90 days go to the trash by themselves; off at first |
| CAP-061 | P2 | "Keep it" for a screenshot that never goes |
| CAP-062 | P1 | only files that Daylayer saved and nobody changed since are tidied |

## User experience and implementation

Portal Screenshot/ScreenCast for consent; X11 adapter separately. Crop in physical image coordinates with DPR mapping. Qt scene/overlay editor with original immutable asset and layer JSON; render export via QImage/libvips. OCR via Tesseract worker. Irreversible redaction export must remove underlying pixels and sensitive metadata; editable original remains sensitive. Scrolling capture only with an approved source; the user scrolls, or Daylayer does within the limits of [ADR 0013](../adr/0013-scrolling-through-the-portal.md).

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Capture or import and copy in keyboard flow; annotate/crop without altering source; export pixel-verified redaction; test DPI and portal cancel; OCR selectable text; no claim of global pin/scroll without probe.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
