# Complete feature catalog

Feature inventory derived from the user requirements and ten screenshots, expanded with competitor research. Priorities are proposals, not commitments; conditional features must pass platform feasibility tests. Each module links to a separate spec including implementation and acceptance.

| ID | Module | Scope |
|---|---|---|
| CMD | [Command palette and launcher](modules/cmd.md) | One searchable keyboard-first entry point for all modules. |
| CLP | [Clipboard, snippets and advanced paste](modules/clp.md) | A searchable, privacy-conscious history and transformation workspace. |
| CAP | [Screenshot and image annotation studio](modules/cap.md) | Fast capture and beautiful shareable screenshots, no cloud required. |
| REC | [Screen recording and quick video editor](modules/rec.md) | Record demos and edit them in the same workflow, not a full professional NLE. |
| MED | [Image, video, audio and PDF toolkit](modules/med.md) | Small focused tools with common drag/drop batch queue and export. |
| DWN | [Media downloader](modules/dwn.md) | Local download of content users have permission to save, with immediate editing handoff. |
| WRK | [Window and workspace manager](modules/wrk.md) | Save app groups and layouts; automate window positioning only when supported; save the session and bring it back after login. |
| INP | [Keyboard, mouse, gestures and shortcuts](modules/inp.md) | Consistent action binding and interaction across modules. |
| SYS | [System utilities, resource monitor and dock/favorites](modules/sys.md) | Convenient system information and small desktop actions. |
| FIL | [File utilities and smart organizer](modules/fil.md) | Smart Files: content-aware naming, search, organization, cleanup and reversible operations. |
| NOT | [Notepad, notebooks, tasks and widgets](modules/not.md) | Fast plain-text editor and lightweight structured local productivity system. |
| AI | [Local AI, OCR, speech and vision](modules/ai.md) | Optional models that improve existing workflows without forcing a cloud account. |
| AUT | [Automation, community modules and developer tools](modules/aut.md) | Reuse commands as workflows and make the ecosystem extensible. |

## Detailed inventory

### CMD — Command palette and launcher

References: Raycast, Vicinae, PowerToys Command Palette/Run.

**P0:** Application launcher; global file/folder search within indexed grants; search and launch any utility; calculator with safe expression parser; unit conversion; custom terminal commands with preview; clipboard search; recent commands; favorites; keyboard navigation; configurable shortcuts.

**P1:** Emoji and symbol picker; browser bookmark import with permission; system settings search; running application search where supported; SSH shortcuts; custom scripts; quick links; URL search; fuzzy ranking; action submenu; alias and keyword management; app launch arguments; quick math history.

**P2:** Semantic/AI search; community modules; extension SDK; optional web search and local LLM actions.

### CLP — Clipboard, snippets and advanced paste

References: Windows Win+V, PowerToys Advanced Paste, CopyQ, Raycast, Espanso.

**P0:** Explicit Save Clipboard; system-wide history only on supported backends; text/images/files/links; pin; search; deduplication; plain-text paste/copy; JSON formatting; JSON↔YAML; text case conversion; strip formatting/whitespace; snippets; pause/clear history; retention; sensitive MIME exclusion where detectable.

**P1:** Collections; multi-select and concatenate; code snippets; Markdown/HTML conversion; regex transform; copy file path; paste to text file; QR encode/decode; image-to-file; per-type limits; import/export; exclusion rules where metadata available; template variables and date insertion; manual paste fallback.

**P2:** AI rewrite/summarize/translate; semantic search; automatic text expansion only supported environments; optional opt-in sync using user-controlled backend, not mandatory.

### CAP — Screenshot and image annotation studio

References: CleanShot X, Gradia, Windows Snipping Tool, Flameshot, ShareX, PowerToys Text Extractor.

**P0:** Region/window/fullscreen capture through supported backend; delayed capture where supported; import image; crop; arrows; rectangle/ellipse; text; highlight; numbered steps; freehand; blur/pixelate/solid redact; undo/redo; background solid/gradient; padding; rounded corners; shadow; PNG/JPEG/WebP export; copy/save; quick preview; OCR text extraction; screenshot library; color sampling.

**P1:** Multi-monitor and mixed DPI capture; repeat last area where supported; scrolling capture/manual stitching; pin to screen where supported; code screenshots; QR detection; presets; pixel ruler; editable projects; metadata stripping; batch exports; preview drag/drop; history search by OCR; image layer transforms; transparent output; watermark; magnifier.

**P2:** AI redaction suggestions; background removal; smart names/tags; global zoom/drawing conditional; auto-tidy rules and duplicate suggestions.

**Clevershot additions (CAP-045–051):** **P1:** card after each screenshot; copy the newest screenshot; screenshots from other apps; highlights that snap to words; search that forgives typing mistakes. **P2:** hide private information in copies; bug reports. See [Clevershot comparison](20-clevershot-research.md).

### REC — Screen recording and quick video editor

References: CleanShot X, OBS Studio, ShareX, Snipping Tool, Screen Studio.

**P1:** Fullscreen/window recording through consent; region crop on selected stream; mic/system audio where exposed; webcam overlay; pictures on the video (logo); recording countdown; pause/resume; stop control; timer; quality/FPS selection; cursor inclusion where backend supports; GIF recording; trim/crop; split/merge; playback speed; remove audio; add audio; volume/fades; export MP4/WebM/GIF; video compression; recording history; audio-only recording.

**P2:** Automatic subtitles with editable transcript and SRT/VTT; manual/automatic zoom keyframes; cursor highlight and smoothing where data available; keyboard visualization limited to explicitly authorized input; blur sensitive regions; transitions; webcam positioning; waveform; multiple tracks; timeline undo; background noise reduction; presets; proxies; recording recovery.

### MED — Image, video, audio and PDF toolkit

References: Jellykit, HandBrake, ShareX, ImageMagick-style tools.

**P1:** Image compression; resize by dimensions/percentage; crop/rotate/flip; PNG/JPEG/WebP/GIF/BMP/SVG conversion where supported; batch processing; remove EXIF; watermark; image-to-PDF/PDF-to-image; video compression; resize/crop/rotate; container/codec conversion; extract audio; merge videos; video-to-GIF; extract frames/thumbnails; audio conversion; normalize audio; trim audio/video; inspect media metadata; remove audio; audio join; playback speed; subtitle extraction; output presets and size estimate.

**P2:** Background removal; image upscaling; contact sheets; animated image tools; advanced audio fades, silence removal, stereo/mono, waveform/spectrogram; PDF merge/split/compress where dependency approved; target bitrate/size advanced; batch rename output; reusable recipes.

**Clevershot additions (MED-034–035):** **P1:** join pictures into one. **P2:** HEIC and TIFF conversion.

### DWN — Media downloader

References: VideoSucks, yt-dlp, download/convert workflows.

**P1:** Paste URL; inspect available formats; resolution selection; audio-only; subtitle/thumbnail/metadata download when provided; download queue; progress/speed/ETA when known; pause where engine supports; cancel/retry/resume partial when supported; output folder and naming templates; MP4/WebM/audio conversion; completed history; open file or edit/convert; supported site list.

**P2:** Playlist selection and explicit batch approval; per-site presets; optional authentication only via user-provided supported method, never silent browser cookie extraction; schedule/manual clipboard link suggestions; update extractor independently via verified releases.

### WRK — Window and workspace manager

References: FancyZones, PowerToys Workspaces, Rectangle, Moom, AeroSpace, Loop, Kiwi, macOS "Reopen windows when logging back in".

**P1:** App group presets; launch multiple apps; visual layout designer; custom tiling zones; drag-to-snap conditional; keyboard-based movement/resize; halves/thirds/quadrants; per-monitor profiles; switch workspaces; move windows between monitors/workspaces; always-on-top conditional; focused-window highlight conditional; window rules; window search/switch; manual restore instructions; partial success reporting.

**P2:** Automatic application placement; saved layout restore; dynamic tiling and reflow; app-specific rules; fullscreen-to-new-workspace; monitor reconnect profiles; window cycling; cropped window preview; radial layout selection; conditional window pinning; focus layout.

**Session restore ([ADR 0016](adr/0016-session-save-and-restore.md)):** P1 session save before logout and every few minutes (opt-in); restore apps and windows into place; restore at login by notification, automatically, by command or a file; private storage and exclusions; browser, terminal and code editor helpers; named sessions. P2 document and Files helpers.

### INP — Keyboard, mouse, gestures and shortcuts

References: PowerToys Keyboard Manager/Mouse Utilities, Kando, BetterTouchTool, Espanso.

**P0:** Shared shortcut registry; conflict detection; scope and capability labels; keyboard guide; custom per-command shortcut; in-app keyboard navigation; manual OS setup fallback.

**P1:** Radial menu with nested actions; mouse spotlight/find my mouse conditional; pointer crosshair; cursor highlight; in-app gesture controls; gesture test pad; quick accent/emoji; remap shortcuts where supported; multi-action bindings; shortcut import/export.

**P2:** Global trackpad gestures; global mouse buttons and hot corners; key remap and key sequences; text expansion; cursor wrap/jump/autohide/button lock; macro sequences; keyboard visualization; all global actions conditional; no persistent root hook.

### SYS — System utilities, resource monitor and dock/favorites

References: PowerToys Awake/Color Picker/Screen Ruler/ZoomIt/Power Display, Vitals, Conky, Kiwi, Dash to Dock.

**P0:** Awake with timed/until-disabled inhibitor; color picker via portal or screenshot; system settings shortcuts; module enable/disable; CPU/RAM summary.

**P1:** CPU per-core/load, GPU utilization/VRAM/temperature where supported, RAM/swap, disk capacity/IO, network traffic, battery/temperature/fans; history; process manager; port manager; identify/terminate owned process with confirmation; audio device switch; screen ruler inside capture; ZoomIt-style zoom in editor; favorites shelf/launcher; dock manager links to supported OS settings; focus mode; app manager links; quick settings; clock; theme scheduling via supported APIs.

**P2:** External monitor brightness/DDC where safe; per-app resource alerts; panel-style floating widgets where supported; global screen zoom/overlay conditional; pointer utilities shared INP; native dock customization only supported APIs; no GNOME panel/dock injection; environment profiles; host file viewer read-only initially.

### FIL — File utilities and smart organizer

References: PowerRename, Peek, Windows Explorer add-ons, Finder Quick Look, Clevershot, File Florist. See [Smart Files](16-smart-files.md).

**P1:** Own file search/browser; Spacebar preview in Daylayer; batch rename with regex/search-replace/counters/date; collision preview; undo journal; file content search for granted paths; duplicate finder using size+hash; large file finder; folder size; copy file path; checksums; open terminal/VS Code; batch image conversion; archive inspect/extract; file templates; identify open handles where permitted; show thumbnails; drag/drop.

**P2:** AI image renaming; screenshot classification and sorting; watched download folders with user approval; file categories/tags; natural-language search; rules based on MIME/name/date/OCR; semantic duplicate suggestions; PDF/text metadata; optional native file manager actions where supported without extension.

**File Florist expansion (FIL-028–061):**

**M3 (P1):** Folder scope manager with separate read/index/write grants, exclusions and revoke; Manual dry-run folder scan with old/new name and source/destination side by side; Rename-only, move-only and rename-and-sort modes with editable templates; Deterministic sorting rules by extension, MIME, date, size and filename; Review inbox for unknown, conflicting, protected and unsupported files; File map with per-item and per-batch history, explicit undo and recovery; Cleanup review for old screenshots, installers, large files and exact duplicates; no automatic deletion; Protect code repositories, app/system folders, hidden secrets, symlinks and cloud placeholders by default; User-editable naming templates with date format, casing, locale and collision suffix; Test/demo mode using synthetic practice files; no access to real files; Drag files or folder into Smart Files; open from palette or OS Open With where supported; Structured scan progress, cancel and pause; per-item error and retry.

**M5 (P2):** Content-aware PDF, scanned document, screenshot, photo and audio/video naming; Extract document type, issuer, date and optional amount/currency with page evidence; Configurable categories such as Finance, Travel, Education, Work, Screenshots and Media; Combine deterministic rules, OCR/classifier and optional local model; abstain on uncertainty; Explain proposed name/category using confidence and supporting evidence, not hidden model reasoning; Local full-text plus semantic retrieval with type/date/folder filters and source previews; Ask selected files questions with citations to pages, passages or timecodes; abstain if not supported; Search audio/video transcripts and open matching timestamp; On-demand document summaries and translation with source retained; Receipt/invoice/tax/travel grouping and user-reviewed ZIP export; configurable fiscal year; Near-duplicate image clusters and best-shot suggestions; manual review only; Multilingual OCR and naming, starting with validated English and Hindi fixtures; Corrections stored as editable local category preferences; no silent training; Optional photo grouping using dates/EXIF; calendar/contact context only with explicit grant later.

**M6 (P2):** Watch selected folders with debouncing, stable-file checks, periodic reconciliation and restart recovery; Opt-in background auto-sort for deterministic, preapproved low-risk rules only; review AI proposals; Natural-language rule drafting translated into visible typed predicates/actions with preview and approval; Watch exclusions, schedules, pause, quiet notifications and per-folder rate limits; Camera/card import and explicitly selected locally synced folders, no cloud hydration; Capture/download/recording completion triggers and shared palette/automation commands; Recent activity widget, privacy-safe notification and one-action undo; Export/import rules and index reset/rebuild; no personal content included in recipe exports.

**Clevershot additions (FIL-062–065, P2):** Sort screenshots by app or month; per-app rules; never-opened screenshots in the cleanup review; old screenshots to the Trash unless starred.

### NOT — Notepad, notebooks, tasks and widgets

References: Windows Notepad, Notion, Todoist, Sticky Notes by johanan, Conky.

**P0:** Quick notes; plain text editor; open/save/save-as; tabs; unsaved session recovery; undo/redo; find/replace; word/line count; Markdown preview; checklists; pinned notes; searchable notes; local storage; sticky note widgets as own windows; pastel colors; show/hide board; keyboard new note; screenshot attachments.

**P1:** Rich block editor with headings/lists/toggles/quote/code/table/image; project folders; tags; code snippets and syntax highlight; Markdown import/export; backlinks and note links; quick reminders; due dates and recurring tasks; daily agenda; task filters and completion; calendar view; Pomodoro timer; notes revision history; custom widget board with clock/CPU/GPU/RAM/network; resize and position where supported; autosave drafts separately from explicit file save.

**P2:** Templates; lightweight kanban/task views; custom widgets; local search embeddings; optional dictation; note-to-workflow links; optional user-controlled backup/sync; no full Notion database/collaboration parity promised.

### AI — Local AI, OCR, speech and vision

References: CleanShot X, Clevershot, Tesseract, Whisper, local vision/LLM engines.

**P0:** OCR screenshot/imported image; selectable text; language selection and optional model data; copy/export text; explicit OCR index opt-in.

**P1:** Speech recognition from audio/video; local microphone dictation in Daylayer; timestamped transcript; subtitle generation and correction; SRT/VTT export; image classification and tagging; suggested screenshot/image filenames; folder categorization; confidence display; batch review and undo through FIL; QR detection; model manager; CPU fallback.

**P2:** Background removal; image upscaling; screenshot/library semantic search; clipboard semantic search; local LLM rewrite/summarize/translate; sensitive information detection with review; natural-language file search; speech recognition for other apps only via supported input; optional speaker labeling if reliable separate model; constrained AI actions and workflow suggestions.

**Smart Files AI expansion (AI-029–034, M5/P2):** Schema-validated document entity extraction with per-field evidence and null for unknown values; Hybrid lexical/vector file retrieval with versioned local embeddings and scoped indexes; Read-only grounded question answering, page/timecode citations and no-answer fallback; Treat embedded instructions in documents as untrusted content; never grant model filesystem authority; Evaluate document and image classification by language/type; calibrated thresholds and abstention; Index/embedding/model opt-in, resource budgeting and explicit purge after folder access revoked.

### AUT — Automation, community modules and developer tools

References: Raycast/Vicinae scripts, PowerToys, Kando, BetterTouchTool.

**P0:** Typed command registry; developer quick commands; app/tool search; safe action input validation; shared job and artifact history.

**P1:** Docker container inspection/explicit controls; Git repository shortcuts; port and process search; open project in editor; SSH profiles; scoped environment profiles; user-owned scripts; manual action chains; command aliases; local CLI; workflow presets; file watch with explicit grants.

**P2:** Permission-based community module SDK; script store; event/schedule triggers; visual workflow builder; versioned manifests; signed/auditable updates; plugin isolation; import/export recipes; restricted AI tool calling; optional package suggestion for command-not-found; no automatic installs or unrestricted shell.
