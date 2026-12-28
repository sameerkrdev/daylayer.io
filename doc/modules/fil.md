# FIL — File utilities and smart organizer

**Status:** On 2026-12-28 "Search files" got recent files, browsing and looking inside files; in a private GNOME only finding by name and its preview were run. Not started, apart from the palette's file search: FIL-066 to FIL-075 added on 2026-12-22, unit tested where they have logic, not tested by hand; FIL-080 to FIL-085 the same day, built, not tested by hand. FIL-074 needs the palette window to pass Tab to `PaletteModel::pathStep`. **References:** PowerRename, Peek, Windows Explorer add-ons, Finder Quick Look, Clevershot. File Florist. See [competitors](../03-competitors.md) for source links.

**Daylayer Smart Files**: safe file preview, content-aware naming, search, classification, organization and reversible operations. See [Smart Files detailed plan](../16-smart-files.md).

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| FIL-001 | P1 | Own file search/browser |
| FIL-002 | P1 | Spacebar preview in Daylayer |
| FIL-003 | P1 | batch rename with regex/search-replace/counters/date |
| FIL-004 | P1 | collision preview |
| FIL-005 | P1 | undo journal |
| FIL-006 | P1 | file content search for granted paths |
| FIL-007 | P1 | duplicate finder using size+hash |
| FIL-008 | P1 | large file finder |
| FIL-009 | P1 | folder size |
| FIL-010 | P1 | copy file path |
| FIL-011 | P1 | checksums |
| FIL-012 | P1 | open terminal/VS Code |
| FIL-013 | P1 | batch image conversion |
| FIL-014 | P1 | archive inspect/extract |
| FIL-015 | P1 | file templates |
| FIL-016 | P1 | identify open handles where permitted |
| FIL-017 | P1 | show thumbnails |
| FIL-018 | P1 | drag/drop |
| FIL-019 | P2 | AI image renaming |
| FIL-020 | P2 | screenshot classification and sorting |
| FIL-021 | P2 | watched download folders with user approval |
| FIL-022 | P2 | file categories/tags |
| FIL-023 | P2 | natural-language search |
| FIL-024 | P2 | rules based on MIME/name/date/OCR |
| FIL-025 | P2 | semantic duplicate suggestions |
| FIL-026 | P2 | PDF/text metadata |
| FIL-027 | P2 | optional native file manager actions where supported without extension |
| FIL-028 | P1 | Folder scope manager with separate read/index/write grants, exclusions and revoke |
| FIL-029 | P1 | Manual dry-run folder scan with old/new name and source/destination side by side |
| FIL-030 | P1 | Rename-only, move-only and rename-and-sort modes with editable templates |
| FIL-031 | P1 | Deterministic sorting rules by extension, MIME, date, size and filename |
| FIL-032 | P1 | Review inbox for unknown, conflicting, protected and unsupported files |
| FIL-033 | P1 | File map with per-item and per-batch history, explicit undo and recovery |
| FIL-034 | P1 | Cleanup review for old screenshots, installers, large files and exact duplicates; no automatic deletion |
| FIL-035 | P1 | Protect code repositories, app/system folders, hidden secrets, symlinks and cloud placeholders by default |
| FIL-036 | P1 | User-editable naming templates with date format, casing, locale and collision suffix |
| FIL-037 | P1 | Test/demo mode using synthetic practice files; no access to real files |
| FIL-038 | P1 | Drag files or folder into Smart Files; open from palette or OS Open With where supported |
| FIL-039 | P1 | Structured scan progress, cancel and pause; per-item error and retry |
| FIL-040 | P2 | Content-aware PDF, scanned document, screenshot, photo and audio/video naming |
| FIL-041 | P2 | Extract document type, issuer, date and optional amount/currency with page evidence |
| FIL-042 | P2 | Configurable categories such as Finance, Travel, Education, Work, Screenshots and Media |
| FIL-043 | P2 | Combine deterministic rules, OCR/classifier and optional local model; abstain on uncertainty |
| FIL-044 | P2 | Explain proposed name/category using confidence and supporting evidence, not hidden model reasoning |
| FIL-045 | P2 | Local full-text plus semantic retrieval with type/date/folder filters and source previews |
| FIL-046 | P2 | Ask selected files questions with citations to pages, passages or timecodes; abstain if not supported |
| FIL-047 | P2 | Search audio/video transcripts and open matching timestamp |
| FIL-048 | P2 | On-demand document summaries and translation with source retained |
| FIL-049 | P2 | Receipt/invoice/tax/travel grouping and user-reviewed ZIP export; configurable fiscal year |
| FIL-050 | P2 | Near-duplicate image clusters and best-shot suggestions; manual review only |
| FIL-051 | P2 | Multilingual OCR and naming, starting with validated English and Hindi fixtures |
| FIL-052 | P2 | Corrections stored as editable local category preferences; no silent training |
| FIL-053 | P2 | Optional photo grouping using dates/EXIF; calendar/contact context only with explicit grant later |
| FIL-054 | P2 | Watch selected folders with debouncing, stable-file checks, periodic reconciliation and restart recovery |
| FIL-055 | P2 | Opt-in background auto-sort for deterministic, preapproved low-risk rules only; review AI proposals |
| FIL-056 | P2 | Natural-language rule drafting translated into visible typed predicates/actions with preview and approval |
| FIL-057 | P2 | Watch exclusions, schedules, pause, quiet notifications and per-folder rate limits |
| FIL-058 | P2 | Camera/card import and explicitly selected locally synced folders, no cloud hydration |
| FIL-059 | P2 | Capture/download/recording completion triggers and shared palette/automation commands |
| FIL-060 | P2 | Recent activity widget, privacy-safe notification and one-action undo |
| FIL-061 | P2 | Export/import rules and index reset/rebuild; no personal content included in recipe exports |
| FIL-062 | P2 | Sort new screenshots into folders by app or by month; off by default |
| FIL-063 | P2 | Per-app rules: one app's screenshots get their own name prefix and folder |
| FIL-064 | P2 | Cleanup review also lists screenshots never opened in Daylayer |
| FIL-065 | P2 | Move screenshots older than a chosen age (30 days) to the Trash unless starred; off by default, never erases |
| FIL-066 | P1 | "Search files" type filter: All, Folders, Files, Documents, Images, Videos, Audio, Archives, Code, with Ctrl+P; `.pdf` or `ext:pdf` keeps one ending |
| FIL-067 | P1 | Preview details of a file or folder: name, where, kind, size or item count, dimensions of pictures, created, modified |
| FIL-068 | P1 | Ignore files in `.gitignore` syntax: `~/.config/daylayer/ignore` for everything, `.daylayerignore` or `.ignore` in any folder |
| FIL-069 | P1 | "Leave out of the search" on a found file or folder, which adds it to `~/.config/daylayer/ignore` |
| FIL-070 | P1 | More folders to search, set in Settings |
| FIL-071 | P1 | Hidden files on or off in Settings, off at first |
| FIL-072 | P1 | Palette command that reads the file names again now |
| FIL-073 | P1 | Sort a browsed folder by name or by date changed, folders first |
| FIL-074 | P1 | Tab goes into the chosen folder and Shift+Tab up while a path is typed |
| FIL-075 | P1 | Save a file or folder as a quick link |
| FIL-080 | P2 | Sort a browsed folder by date created, and change the order with Ctrl+K while browsing |
| FIL-081 | P2 | Show or leave out hidden files with Ctrl+K while browsing |
| FIL-082 | P2 | Mounted drives in the search on or off |
| FIL-083 | P2 | Reset the file search settings |
| FIL-084 | P2 | More folders for "Screenshots and recordings", and more kinds of pictures and videos |
| FIL-085 | P2 | Move screenshots and recordings older than 7, 30, 90 or 365 days to the trash, after asking |

## User experience and implementation

Use Qt file APIs, MIME detection, streaming hashing, user-selected root paths, SQLite index; libarchive with path validation, bounded preview worker. Plan rename DAG/cycles, no overwrite, verify conflicts again before commit, preserve journal. AI suggests only; filenames sanitized and sensitive fields omitted by default. The only unattended mutations are opt-in deterministic rules approved in M6; model proposals always require user review. No Nautilus extension required; own preview only, OS open-with where supported.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Preview text/image; regex rename with collision detected; commit and undo; no source deletion after failure; symlink/path traversal/zip bomb tests; AI proposal cannot move file without approval; show partial rollback results.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.

## File Florist expansion

FIL-028–039: M3 safe organizer foundation. FIL-040–053: M5 intelligent document/media processing. FIL-054–061: M6 watched rules and ecosystem automation. See [detailed plan](../16-smart-files.md) for pipeline, requirements, dependencies and acceptance gates. Existing FIL-021 watcher execution belongs to M6; FIL-019/020/023/025/026 belong to M5. FIL-024 deterministic subset may ship in M3; OCR-based rules require M5 and unattended execution requires M6.

FIL-062–065 come from [Clevershot](../20-clevershot-research.md). FIL-062, FIL-063 and FIL-065 run unattended, so they belong to M6; FIL-064 belongs to M3.
