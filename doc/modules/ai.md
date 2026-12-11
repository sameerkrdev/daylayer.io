# AI — Local AI, OCR, speech and vision

**Status:** Not started, apart from asking Claude's command line or Ollama from the palette (AI-023 in part). **References:** CleanShot X, Clevershot, Tesseract, Whisper, local vision/LLM engines. File Florist. See [competitors](../03-competitors.md) for source links.

Optional models that improve existing workflows without forcing a cloud account.

## Feature requirements

| Feature ID | Priority | Requirement |
|---|---|---|
| AI-001 | P0 | OCR screenshot/imported image |
| AI-002 | P0 | selectable text |
| AI-003 | P0 | language selection and optional model data |
| AI-004 | P0 | copy/export text |
| AI-005 | P0 | explicit OCR index opt-in |
| AI-006 | P1 | Speech recognition from audio/video |
| AI-007 | P1 | local microphone dictation in Daylayer |
| AI-008 | P1 | timestamped transcript |
| AI-009 | P1 | subtitle generation and correction |
| AI-010 | P1 | SRT/VTT export |
| AI-011 | P1 | image classification and tagging |
| AI-012 | P1 | suggested screenshot/image filenames |
| AI-013 | P1 | folder categorization |
| AI-014 | P1 | confidence display |
| AI-015 | P1 | batch review and undo through FIL |
| AI-016 | P1 | QR detection |
| AI-017 | P1 | model manager |
| AI-018 | P1 | CPU fallback |
| AI-019 | P2 | Background removal |
| AI-020 | P2 | image upscaling |
| AI-021 | P2 | screenshot/library semantic search |
| AI-022 | P2 | clipboard semantic search |
| AI-023 | P2 | local LLM rewrite/summarize/translate |
| AI-024 | P2 | sensitive information detection with review |
| AI-025 | P2 | natural-language file search |
| AI-026 | P2 | speech recognition for other apps only via supported input |
| AI-027 | P2 | optional speaker labeling if reliable separate model |
| AI-028 | P2 | constrained AI actions and workflow suggestions |
| AI-029 | P2 | Schema-validated document entity extraction with per-field evidence and null for unknown values |
| AI-030 | P2 | Hybrid lexical/vector file retrieval with versioned local embeddings and scoped indexes |
| AI-031 | P2 | Read-only grounded question answering, page/timecode citations and no-answer fallback |
| AI-032 | P2 | Treat embedded instructions in documents as untrusted content; never grant model filesystem authority |
| AI-033 | P2 | Evaluate document and image classification by language/type; calibrated thresholds and abstention |
| AI-034 | P2 | Index/embedding/model opt-in, resource budgeting and explicit purge after folder access revoked |

## User experience and implementation

Tesseract OCR, whisper.cpp speech worker, ONNX classifier/embeddings/segmentation, optional llama.cpp vision/text model. Models separate signed manifests with provenance, license, hash, size, RAM/VRAM estimate, supported languages; downloads explicit. OCR plus model-generated filename slug, deterministic fallback when low confidence; filter sensitive text from suggested names. AI cannot execute arbitrary commands or rename/move files automatically.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

## Acceptance tests

Offline OCR on fixture after model installed; subtitle timestamps valid and editable; noisy audio errors explained; model missing/cancel/CPU fallback; no network inference by default; classification confidence and proposed changes reviewed; do not assert perfect accuracy or redaction.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.

## Smart Files integration

AI-029–034 belong to M5 and provide evidence-rich classification, extraction and retrieval to FIL. Models never move files. Only the FIL planner can commit an explicitly approved plan or a deterministic, narrowly preauthorized rule in M6. See [Smart Files](../16-smart-files.md).
