# AI — Local AI, OCR, speech and vision

**Status:** AI-040 to AI-055 implemented on Linux, unit tested with stand-in servers and rendered offscreen; not tested by hand, nor with a real Ollama, a real key or typing into apps. Also built: text and codes from pictures (AI-001 to AI-005, AI-016) and dictation (AI-007, AI-026, AI-017 for speech models), with optional programs on this computer ([ADR 0022](../adr/0022-local-reading-and-dictation.md)). Tested only with stand-ins for Tesseract, zbarimg, `pw-record` and Whisper; never run with the real programs, a real voice or by hand. AI-023 in part, through AI commands. The rest is not started. **References:** CleanShot X, Clevershot, Tesseract, Whisper, local vision/LLM engines. File Florist. See [competitors](../03-competitors.md) for source links.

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
| AI-040 | P1 | Answers from Ollama's local API, streamed, with a choice of the installed models |
| AI-041 | P1 | Answers from any OpenAI-compatible server or service, with a list of known ones, and which have a free tier |
| AI-042 | P1 | Answers from Claude Code with the user's own account, without tools, streamed, with a choice of model |
| AI-043 | P1 | Keys in the desktop's Secret Service or an environment variable; plain http only to this computer |
| AI-044 | P1 | Show where the text goes before it is sent, worked out from the address |
| AI-045 | P1 | Chat window: streamed Markdown, stop, copy, answer again, edit an earlier message, follow-ups |
| AI-046 | P1 | Chat history on this computer: search, name, pin, delete, turn off, delete all |
| AI-047 | P1 | Quick AI in the palette: answer in place, follow-up, continue in the chat window |
| AI-048 | P1 | Model per chat |
| AI-049 | P2 | Presets: instructions and a model for a chat, each a palette command |
| AI-050 | P1 | AI commands as palette commands with their own keys, showing the text and where it goes first |
| AI-051 | P1 | The user's own AI commands with snippet placeholders and a model each: create, edit, duplicate, delete |
| AI-052 | P2 | An AI command's answer shown, copied, or typed into the app the user came from after Enter |
| AI-053 | P2 | Import and export of AI commands and presets as JSON, without models |
| AI-054 | P2 | A text about the user, and facts they asked to remember, sent with questions and chats |
| AI-055 | P1 | Test a provider from the settings; download an Ollama model by name |

## Text from pictures and dictation, as built

- Reading (`app/vision/picture_reader.cpp`, `core/vision/picture_text.cpp`): the picture goes to `tesseract` and `zbarimg` through a pipe. Only text goes straight to the clipboard; anything with a code, or a problem, opens as a page in the palette.
- Places: "Copy text from the screen" (Ctrl+Alt+O at first; the capture overlay in a mode that saves nothing), screenshots, picture files, the clipboard history, the image editor.
- Index (`app/vision/text_index.cpp`): off at first, `~/.local/share/daylayer/picture-text.json`, the newest 1,000 screenshots and the copied pictures. Text of pictures that end with Daylayer stays in memory.
- Dictation (`app/dictation/`, `core/dictation/dictation.cpp`): `pw-record`, then `whisper-cli` or `whisper`, then local tidy rules, then `Dictation::setRewriter()` if one is set, then the text is typed or shown.
- Not possible: holding a key to talk, or pressing one twice (no key hook, rule 2).
- Not built: styles per app, text around the cursor, statistics, a practice field, pausing media, sounds, pressing Enter afterwards.

## User experience and implementation

Tesseract OCR, whisper.cpp speech worker, ONNX classifier/embeddings/segmentation, optional llama.cpp vision/text model. Models separate signed manifests with provenance, license, hash, size, RAM/VRAM estimate, supported languages; downloads explicit. OCR plus model-generated filename slug, deterministic fallback when low confidence; filter sensitive text from suggested names. AI cannot execute arbitrary commands or rename/move files automatically.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

### Answers and chat (AI-040 to AI-055)

Decisions in [ADR 0017](../adr/0017-ai-providers.md). `core/ai` builds requests, reads the streams and keeps the files; `app/ai` has the network, Claude Code, the keyring and the object behind the QML in `app/qml/ai`.

- The default is what is installed: Ollama, else Claude Code, else a server the user added on this computer. A service on the internet is used only when chosen by name.
- Ollama gets a context of 8192 tokens, because its own default can be smaller and cuts off without saying so. A long chat still loses its start; it is not summarised.
- The services in the settings were not tried with a key. Which of them have a free tier has to be checked again before each release.
- An answer of more than 2 million characters is cut off, and a request that brings nothing for 5 minutes ends.
- Not there: tools, web search, attachments, temperature, reasoning effort, branches, Codex, starting the Ollama server, deleting its models.

## Acceptance tests

Offline OCR on fixture after model installed; subtitle timestamps valid and editable; noisy audio errors explained; model missing/cancel/CPU fallback; no network inference by default; classification confidence and proposed changes reviewed; do not assert perfect accuracy or redaction.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.

## Smart Files integration

AI-029–034 belong to M5 and provide evidence-rich classification, extraction and retrieval to FIL. Models never move files. Only the FIL planner can commit an explicitly approved plan or a deterministic, narrowly preauthorized rule in M6. See [Smart Files](../16-smart-files.md).
