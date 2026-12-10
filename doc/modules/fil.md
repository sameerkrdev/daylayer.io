# FIL — File utilities and smart organizer

**Status:** Not started. **References:** PowerRename, Peek, Windows Explorer add-ons, Finder Quick Look, Clevershot. See [competitors](../03-competitors.md) for source links.

Safe file preview, transformations, organization and reversible rename.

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

## User experience and implementation

Use Qt file APIs, MIME detection, streaming hashing, user-selected root paths, SQLite index; libarchive with path validation, bounded preview worker. Plan rename DAG/cycles, no overwrite, verify conflicts again before commit, preserve journal. AI suggests only; filenames sanitized, never expose recognized secrets. No Nautilus extension required; own preview only, OS open-with where supported.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Preview text/image; regex rename with collision detected; commit and undo; no source deletion after failure; symlink/path traversal/zip bomb tests; AI proposal cannot move file without approval; show partial rollback results.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.
