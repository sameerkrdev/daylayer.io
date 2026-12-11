# Daylayer Smart Files — File Florist research and implementation plan

**Research date:** 2026-12-10. **Status:** Proposed, not implemented. **Owner modules:** FIL (file operations), AI (analysis), AUT (triggers). **Dependencies:** CMD, CAP, REC, DWN, MED, core jobs/storage/permissions. No additional top-level module or shell extension.

## Research and market positioning

[File Florist](https://fileflorist.com/) is an Apple Silicon macOS 26+ organizer. Its website describes 56 capabilities and 21 recognized file kinds. The intended workflow is folder selection, preview and approval, followed by reversible organization. It advertises local rules, a trained 14-document-type English/Hindi model and Apple Intelligence. Its advertised functions include content-based naming of documents and media, background sorting, custom rules, correction preferences, semantic retrieval, file Q&A, media timestamp search, cleanup and history. Finder integration, Apple Shortcuts, menu-bar access and accessibility are part of its Mac experience. The official site lists a $9.99 first-50-user promotion against $19.99 regular one-time pricing. No upload/account is advertised; licensing and update checks use the internet. These are vendor claims, not measured results. Its Apple-specific integrations are not Linux requirements. [Privacy](https://fileflorist.com/privacy) · [Auto-sort guide](https://fileflorist.com/auto-sort-downloads-mac) · [Secondary review](https://thefindstore.store/finds/file-florist-mac-file-organizer/).

Daylayer should independently implement comparable workflows, not copy proprietary code or branding. Its proposed advantages are free/open-source distribution, Linux availability, replaceable optional models, no license-server requirement, integration with other Daylayer modules, transparent scope and safe automation. Do not claim more accurate models or faster operation without benchmarks.

## Requirements and milestones

The stable IDs are normative in [FIL](modules/fil.md) and [AI](modules/ai.md). Existing IDs remain unchanged. The phase mapping below adds 34 FIL and six AI requirements. P1 and P2 priorities are proposed; phase gates take precedence over the label.

### M3 — File management foundation (P1)

Deliver deterministic preview and safe file organization first. Choose folders and operations, dry run, manually approve rename/move, compare old/new names and source/destination, classify using file metadata, resolve collisions, inspect files, review large/old/exact duplicate items and recover operations. Demo with synthetic files. Never auto-delete, never scan the entire home directory by default, no model requirement. Existing basic batch rename and preview stay here.

### M5 — Content-aware intelligence (P2)

Analyze documents and media after explicit grants and model installation. Extract text/metadata, classify and generate naming proposals with evidence. Add semantic search, citation-based Q&A, media timestamp retrieval, receipt bundles, photo grouping and near-duplicate review. Begin with English/Hindi fixtures; add languages only after evaluation. Model output is untrusted and can never perform a filesystem write. Every AI-generated plan is reviewed.

### M6 — Watchers and automation (P2)

Implement scoped, restart-safe watchers, deterministic rule builder and opt-in auto-sort. Natural-language rule input is compiled to a visible typed rule, simulated and explicitly accepted. Only narrowly preauthorized deterministic rules may automatically rename or move files within their granted roots. High-risk and AI-derived actions go to review. Connect new screenshots, recordings and completed downloads to the same workflow. Rule import/export, pause/quiet hours, activity notifications and undo. No background model invocation without separate consent.

| ID | Milestone | Priority | Requirement |
|---|---|---|---|
| FIL-028 | M3 | P1 | Folder scope manager with separate read/index/write grants, exclusions and revoke |
| FIL-029 | M3 | P1 | Manual dry-run folder scan with old/new name and source/destination side by side |
| FIL-030 | M3 | P1 | Rename-only, move-only and rename-and-sort modes with editable templates |
| FIL-031 | M3 | P1 | Deterministic sorting rules by extension, MIME, date, size and filename |
| FIL-032 | M3 | P1 | Review inbox for unknown, conflicting, protected and unsupported files |
| FIL-033 | M3 | P1 | File map with per-item and per-batch history, explicit undo and recovery |
| FIL-034 | M3 | P1 | Cleanup review for old screenshots, installers, large files and exact duplicates; no automatic deletion |
| FIL-035 | M3 | P1 | Protect code repositories, app/system folders, hidden secrets, symlinks and cloud placeholders by default |
| FIL-036 | M3 | P1 | User-editable naming templates with date format, casing, locale and collision suffix |
| FIL-037 | M3 | P1 | Test/demo mode using synthetic practice files; no access to real files |
| FIL-038 | M3 | P1 | Drag files or folder into Smart Files; open from palette or OS Open With where supported |
| FIL-039 | M3 | P1 | Structured scan progress, cancel and pause; per-item error and retry |
| FIL-040 | M5 | P2 | Content-aware PDF, scanned document, screenshot, photo and audio/video naming |
| FIL-041 | M5 | P2 | Extract document type, issuer, date and optional amount/currency with page evidence |
| FIL-042 | M5 | P2 | Configurable categories such as Finance, Travel, Education, Work, Screenshots and Media |
| FIL-043 | M5 | P2 | Combine deterministic rules, OCR/classifier and optional local model; abstain on uncertainty |
| FIL-044 | M5 | P2 | Explain proposed name/category using confidence and supporting evidence, not hidden model reasoning |
| FIL-045 | M5 | P2 | Local full-text plus semantic retrieval with type/date/folder filters and source previews |
| FIL-046 | M5 | P2 | Ask selected files questions with citations to pages, passages or timecodes; abstain if not supported |
| FIL-047 | M5 | P2 | Search audio/video transcripts and open matching timestamp |
| FIL-048 | M5 | P2 | On-demand document summaries and translation with source retained |
| FIL-049 | M5 | P2 | Receipt/invoice/tax/travel grouping and user-reviewed ZIP export; configurable fiscal year |
| FIL-050 | M5 | P2 | Near-duplicate image clusters and best-shot suggestions; manual review only |
| FIL-051 | M5 | P2 | Multilingual OCR and naming, starting with validated English and Hindi fixtures |
| FIL-052 | M5 | P2 | Corrections stored as editable local category preferences; no silent training |
| FIL-053 | M5 | P2 | Optional photo grouping using dates/EXIF; calendar/contact context only with explicit grant later |
| FIL-054 | M6 | P2 | Watch selected folders with debouncing, stable-file checks, periodic reconciliation and restart recovery |
| FIL-055 | M6 | P2 | Opt-in background auto-sort for deterministic, preapproved low-risk rules only; review AI proposals |
| FIL-056 | M6 | P2 | Natural-language rule drafting translated into visible typed predicates/actions with preview and approval |
| FIL-057 | M6 | P2 | Watch exclusions, schedules, pause, quiet notifications and per-folder rate limits |
| FIL-058 | M6 | P2 | Camera/card import and explicitly selected locally synced folders, no cloud hydration |
| FIL-059 | M6 | P2 | Capture/download/recording completion triggers and shared palette/automation commands |
| FIL-060 | M6 | P2 | Recent activity widget, privacy-safe notification and one-action undo |
| FIL-061 | M6 | P2 | Export/import rules and index reset/rebuild; no personal content included in recipe exports |
| AI-029 | M5 | P2 | Schema-validated document entity extraction with per-field evidence and null for unknown values |
| AI-030 | M5 | P2 | Hybrid lexical/vector file retrieval with versioned local embeddings and scoped indexes |
| AI-031 | M5 | P2 | Read-only grounded question answering, page/timecode citations and no-answer fallback |
| AI-032 | M5 | P2 | Treat embedded instructions in documents as untrusted content; never grant model filesystem authority |
| AI-033 | M5 | P2 | Evaluate document and image classification by language/type; calibrated thresholds and abstention |
| AI-034 | M5 | P2 | Index/embedding/model opt-in, resource budgeting and explicit purge after folder access revoked |

## Proposed UI and example workflows

- **Overview:** selected folders, scan status, pending review and recent reversible operations. No scary cleanup counts or exaggerated space-saving estimates.
- **Review:** split table of original/proposed names, source/destination, confidence and operation type. Detail pane includes thumbnail, extracted fields, source page and edit controls. Bulk approve with explicit selection; mark protected or unknown items. Show why a suggestion was made using actual evidence, not private model reasoning.
- **Search:** palette result and full file workspace share one scoped index. Filters for type, dates, category and folder. Ask view shows source passages/pages/timecodes, opens original, and admits insufficient evidence.
- **Rules:** readable typed conditions, selected destination and template, preview on sample files, expected actions and opt-in toggle. Pause and revoke in one place. No silent adaptation: user corrections suggest editable preferences.
- **History:** inspect plan, per-file status, timestamp, old/new path, undo selected or batch; clear partial failures and conflicts; offer safe recovery location when original path is occupied.
- **Cleanup:** inspect exact duplicate groups, suggested near-duplicates, large files and old items. Explain size estimate and avoid treating last-access timestamp as reliable on all mounts. Never automatically erase originals; allow manual review and separate explicit OS Trash action where supported. The only unattended Trash action is the opt-in one for old screenshots ([FIL-065](modules/fil.md)).

Illustrative examples (synthetic data, naming is configurable):

| Input | Proposed filename | Destination |
|---|---|---|
| IMG_0009.jpg (receipt scan) | 2026-12-10-Receipt-ExampleShop.jpg | Finance/Receipts/2026/ |
| scan_003.pdf (travel booking) | 2026-12-08-Train-Booking.pdf | Travel/2026/ |
| Screenshot_009.png (API error) | 2026-12-10-API-Timeout.png | Screenshots/Development/ |
| recording_004.webm (demo) | 2026-12-10-Checkout-Demo.webm | Media/Demos/ |
| project/.git/config | No change | Protected |

Naming templates can include date/type/issuer; amount and other potentially private fields are off by default. Never infer a person's identity from a photo. For ambiguous fields use unknown/review, not fabricated names.

## Processing pipeline

```text
Folder grant / Daylayer artifact / approved watcher event
  -> Scope and exclusion policy
  -> Stable file detection, fingerprint, MIME and metadata
  -> Bounded extractor (PDF text, OCR, image metadata, transcript)
  -> Deterministic classification + optional local model
  -> Structured proposal, evidence, confidence and conflict checks
  -> Review UI / preapproved deterministic rule gate
  -> Journaled file operation and verification
  -> Index update, activity event, recoverable undo
```

Qt/C++ app process with extraction in helper processes ([ADR 0003](adr/0003-process-model.md)); Qt Core watcher or inotify adapter; use user-owned filesystem paths and root directory descriptors where practical. FTS5 lexical index; bounded optional local embeddings via ONNX Runtime; vector retrieval scoped to grants; optional local LLM via llama.cpp for Q&A. Poppler for PDF pages and text, Tesseract OCR for scans, libvips/Exiv2 for images, ffprobe and whisper.cpp for media. Check version-specific APIs, engine/model licenses, redistribution and CPU fallback before release. [Qt watcher docs](https://doc.qt.io/qt-6/qfilesystemwatcher.html) note monitoring can stop on rename/removal; re-register paths and reconcile periodically. [SQLite FTS5 docs](https://sqlite.org/fts5.html) cover full-text indexing. No server, external vector database or paid AI API required.

File identity: store size, mtime, device/inode where meaningful, bounded/complete hash as appropriate, extraction/model version and grant ID. Avoid stale cache reuse after source changes. Model outputs carry `category`, `fields`, `confidence`, `evidenceRefs`; allow missing fields. Evidence includes page/block/region or transcript time range, source ID and source fingerprint. Raw content indexing and embeddings are separate opt-in; delete derived data when scope revoked. Model confidence thresholds calibrated using labeled fixtures; uncertain proposals remain review-only. No claim of perfect classification.

## Journal, filesystem and watcher safety

Plan records include immutable proposal ID, source identity, exact destination, authorization version and intended action. Validate paths and permissions again before mutation. Avoid symlink races with secure relative operations where feasible; disallow protected folders, executable/bundle/project trees and hidden credentials by default. No clobber, no auto-delete. Detect filename collisions and case/Unicode differences; require resolved plan. Persist intent before mutation, then record verification and completion. Same-filesystem moves use atomic no-replace primitives when supported. Cross-device moves require separately confirmed staged copy, hash verification, durable destination and recoverable source handling; never silently fall back to destructive copy/delete. Database transaction cannot make filesystem operations atomic; recovery reconciles intent with actual source/destination identity after crash. Undo never overwrites a newer file; report conflicts and partial recovery.

Watcher events are hints. Debounce bursts, wait for a stable file, ignore temp/incomplete downloads, recheck at commit, deduplicate self-generated events, reconcile on overflow/restart, unregister revoked folders, enforce resource limits. Do not traverse links, automatically hydrate remote placeholders, or silently index removable drives. Reconfirm scope on mount identity change. Automatic mode default off, deterministic rules only after approval, no cross-volume automation. Quiet notification includes operation count rather than private filenames by default. Disable/pause cancels future work, with explicit handling of in-progress commits.

## Acceptance and metrics

- M3: fixtures for duplicate filenames, case-only rename, cyclic rename, denied permissions, changed source, symlink/path escape, cancellation, disk-full and interrupted commits; no unexpected overwrite or deletion. Recover committed operations and clearly report conflicts. Test same-volume operation separately from cross-volume copy flow.
- M5: labeled synthetic/redacted PDF, image, screenshot and transcript fixtures; measure classification precision/recall, per-field accuracy, abstention and coverage by document type/language. Set release thresholds after baseline evaluation; validate every Q&A citation and test unsupported answers, document prompt injection and missing model. No network during local inference, no mutation authority granted to AI workers.
- M6: file write bursts, partial downloads, event overflow, restarted app or helper, watcher loops, stale grants, revoked rules, removable drive and permissions; verify idempotent processing and deterministic approval. Prove undo on supported operations; show explicit failure status where external changes prevent recovery.
- Performance: bounded worker threads/RAM, batch cancellation, virtualized tables, report p95 proposal time per file type, indexing throughput, idle resource use and index footprint on documented hardware; no invented benchmark results.
- Accessibility: keyboard-only review and approval, visible focus, screen-reader labels for confidence and state, reduced motion, scalable text, no color-only status. Test clean Ubuntu GNOME Wayland without extensions. Optional integration capabilities must be explicitly detected.

## Integration and scope boundaries

Palette searches files and exposes commands, CAP offers OCR/name proposals for new screenshots, REC provides transcripts and timestamps, DWN emits completed-download events, MED outputs linked artifacts, AUT owns trigger scheduling and permission gates, NOT may attach a source reference with explicit action. All share jobs/artifacts/history, not duplicate daemons. No mandatory extension, root access, account, paid model, cloud upload or automatic AI filesystem changes. Optional future macOS Finder/Windows Explorer integrations use native adapters; do not promise equivalent GNOME file-manager menus. File Florist exact functionality and performance were not tested; roadmap is independent design, not a commitment to all 56 advertised features or Apple-specific parity.
