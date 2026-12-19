# Clevershot comparison

[Clevershot](https://clevershot.app/) is a paid screenshot manager for macOS 15 and later. The user asked on 2026-12-11 to plan every feature it has. This page maps each one to a Daylayer feature ID; the build order is in the [roadmap](08-roadmap.md#screenshot-manager-order-proposed).

Read on 2026-12-11: its home page, [features page](https://clevershot.app/features) and all 24 [guides](https://clevershot.app/guides). Not read: the 17 feature detail pages. Nothing was run; the claims are the vendor's.

## Features

"Built" means the code exists; see [progress](09-progress.md) for what was tested.

| Clevershot | Daylayer | State |
|---|---|---|
| Background, padding, corners, shadow, social sizes | CAP-013 to CAP-016 | Built |
| Editor: arrows, steps, text, highlights, redaction | CAP-005 to CAP-012 | Built |
| Highlights that snap to words | CAP-048 | New |
| Area and whole-screen capture on a frozen screen | CAP-001 | Built; window capture planned |
| Timer (3, 5 or 10 seconds), repeat last area | CAP-002, CAP-024 | Planned |
| Pixel ruler, magnifier | CAP-030, CAP-039 | Planned |
| Colour picker | CAP-022 | Built |
| Pin | CAP-026 | Planned |
| Scrolling capture: the user scrolls, sticky headers appear once | CAP-025 | Built, also scrolling by itself |
| Card after a screenshot | CAP-045 with CAP-019, CAP-026, CAP-034 | New |
| Copy the newest screenshot | CAP-046 | New |
| Copy all the text | CAP-020, AI-004 | Planned |
| Blur private information in one click | CAP-040, AI-024 | Planned; blur by hand is built |
| Blur private information in every copy | CAP-049 | New |
| Bug reports | CAP-050 | New |
| Library | CAP-021 | Planned |
| Screenshots from other apps | CAP-047 | New |
| Search the text in pictures | CAP-035, AI-005 | Planned |
| Search that forgives typing mistakes, find similar | CAP-051 | New |
| Search by description | AI-021, AI-025 | Planned |
| Names from the content | FIL-019, AI-012, CAP-042 | Planned |
| Name templates, undo a name | FIL-030, FIL-036, FIL-005 | Planned |
| Per-app rules | FIL-063 | New |
| Rename old screenshots | FIL-029, FIL-040 | Planned |
| Move screenshots off the Desktop | CAP-044, FIL-055 | Planned |
| Sort by app or month | FIL-062 | New |
| Old screenshots to the Trash unless starred | FIL-065 | New |
| Find duplicates | FIL-007, FIL-034, FIL-050 | Planned |
| Find never-opened screenshots | FIL-064 | New |
| Shrink to 250 KB, 500 KB, 1, 2 or 5 MB | MED-001, MED-031 | Planned; resizing is built |
| Convert PNG, JPEG, WebP | MED-004 | Built |
| Convert HEIC and TIFF | MED-035 | New |
| Pictures into one PDF | MED-008 | Planned; joining PDFs is built |
| Pictures side by side in one | MED-034 | New |
| Cut out the subject | CAP-041, MED-025, AI-019 | Planned |

## Limits on Linux

- **App of a screenshot (FIL-062, FIL-063):** GNOME does not tell an app which window is in front. The optional companion extension may give it; not tested. Without it, only sorting by month works.
- **Never opened (FIL-064):** file access times are not reliable, so Daylayer counts only what is opened in its own library.
- **Private information (CAP-049):** text recognition misses things, so the switch must say that it is not a guarantee.
- **Scrolling (CAP-025):** the user scrolls. Daylayer does not send scroll events to other apps.
- **Bug reports (CAP-050):** no account and no token. Daylayer copies the report and opens the new-issue page in the browser; the user pastes the picture and sends it.
- **HEIC (MED-035):** needs a codec whose license and patents must be checked first.
- **Website of a screenshot:** not available on Linux except by reading the address bar's text.

## Where Daylayer already goes further

Screen recording with webcam and sound, code screenshots, the command palette, and it is free and open source. Clevershot says that it does not record video.
