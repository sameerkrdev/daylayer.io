# AI — Local AI, OCR, speech and vision

**Status:** On 2026-12-28 Quick AI, the chat window and the settings were laid out anew; both answered in a private GNOME with a made-up local server, not with a real AI. Keys while dictating follow [ADR 0045](../adr/0045-keys-while-dictating.md) (run in a private GNOME on 2026-12-29 with a synthetic voice, not with a real microphone). AI-160 to AI-180 (the rest of the chat), AI-190 to AI-203 (sign-in for MCP servers, more tools, automations, dictation) and AI-220 to AI-223 (pages of the browser) were built on 2026-12-22: unit tests pass, not tested by hand. AI-110 to AI-137 (tools) were built on 2026-12-22: unit tested, and a run of the chat window with a stand-in model that tries to write notes and read files without leave was refused each time; no real model, MCP server or search service was tried. AI-150 to AI-156 (dictation) were written on 2026-12-22 and are not tested by hand or with a real model. AI-040 to AI-055 implemented on Linux, unit tested with stand-in servers and rendered offscreen; not tested by hand, nor with a real Ollama, a real key or typing into apps. AI-080 to AI-097 are built and unit tested; not tested by hand or with a real model. Also built: text and codes from pictures (AI-001 to AI-005, AI-016) and dictation (AI-007, AI-026, AI-017 for speech models), with optional programs on this computer ([ADR 0022](../adr/0022-local-reading-and-dictation.md)). Tested only with stand-ins for Tesseract, zbarimg, `pw-record` and Whisper; never run with the real programs, a real voice or by hand. AI-023 in part, through AI commands. The rest is not started. **References:** CleanShot X, Clevershot, Tesseract, Whisper, local vision/LLM engines. File Florist. See [competitors](../03-competitors.md) for source links.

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
| AI-080 | P1 | Attach files, pictures, notes, clips, calendar events and selected text to a message, in the chat and the palette |
| AI-081 | P1 | A card for each: what is sent, its text, removable before sending; limits on number and size |
| AI-082 | P1 | Ask about an area of the screen, the window in front or the whole screen; never saved, never Daylayer's own windows |
| AI-083 | P1 | For models that cannot see: the text in a picture, read on this computer |
| AI-084 | P1 | Palette commands that start a question about the selection, a file or the screen |
| AI-085 | P1 | Quick Fix: one key corrects the selected text, shows what changed, and types it back after Enter |
| AI-086 | P1 | Find in a chat, branch, archive, recently deleted with restore, unread marks, Ctrl+1 to Ctrl+9 |
| AI-087 | P2 | A follow-up written while an answer runs waits for it |
| AI-088 | P2 | Chat window: send key, size of the text, over other windows, a notification for an answer nobody saw, no sleep while one runs |
| AI-089 | P1 | Long chats: the older messages reach the model as a summary that the user can read |
| AI-090 | P2 | How long a model thinks first, per chat, where it has the choice |
| AI-091 | P2 | Creativity per chat |
| AI-092 | P1 | A list of all models with size, context and abilities, and a switch for each |
| AI-093 | P2 | Start Ollama's server when it is needed; delete its models |
| AI-094 | P2 | A default model each for the palette, new chats and AI commands |
| AI-095 | P2 | Memory from chats, off at first, with a model the user picks; shown, editable, deletable |
| AI-096 | P2 | Say what is wrong with a provider's settings before it is asked |
| AI-097 | P2 | Icons and tags for AI commands and presets; more built-in ones |
| AI-110 | P1 | Tools for the AI, off at first: one switch for all of them, and one for each |
| AI-111 | P1 | Tool calls with Ollama and OpenAI-compatible servers, streamed, several in a row |
| AI-112 | P1 | A clear message when a model or Claude Code cannot use tools |
| AI-113 | P1 | A card for each change, each sending and each call of a server, with the exact action and every argument |
| AI-114 | P2 | "Always allow" for one tool that changes something; never for one that sends or runs a program, nor in a chat with text of others |
| AI-115 | P1 | Limits per answer: 8 rounds, 20 calls, 20,000 characters from each |
| AI-116 | P1 | What was done shown under the answer, and a log of the last 500 calls |
| AI-117 | P1 | "@" and a name choose the tools, server or skill, in the chat and the palette |
| AI-118 | P1 | Tool: calculator, units and dates |
| AI-119 | P1 | Tool: clipboard history, without pictures |
| AI-120 | P1 | Tools: find files and read text files, in folders the user chose |
| AI-121 | P1 | Tools: find, read and write notes |
| AI-122 | P2 | Tools: snippets and quick links |
| AI-123 | P2 | Tools: read the calendar, free times, add an event |
| AI-124 | P2 | Tools: read and set reminders |
| AI-125 | P2 | Tools: list and place windows, with the GNOME extension |
| AI-126 | P2 | Tool: appearance, notifications, night light, volume and the media player |
| AI-127 | P2 | Tool: search the user guide, which is built in |
| AI-128 | P1 | MCP servers that are programs: arguments one by one, chosen environment only |
| AI-129 | P1 | MCP servers at an address, with its headers from the keyring |
| AI-130 | P1 | Import of `mcpServers` JSON with a review of each server; nothing starts from it |
| AI-131 | P1 | A server's status, tools and log, start and stop |
| AI-132 | P1 | `daylayer mcp`: Daylayer's reading tools for other AI programs, off at first, each with its switch |
| AI-133 | P2 | Skills: `SKILL.md` folders the user adds, each with a switch, read only |
| AI-134 | P2 | Projects: chats with instructions and text files |
| AI-135 | P2 | Automations: prompts at set times while Daylayer runs; missed runs become one |
| AI-136 | P2 | Tool: web search with Brave, Tavily or a SearXNG server the user sets |
| AI-137 | P2 | Tools on or off for one chat |
| AI-150 | P1 | Dictation rewritten by the chosen model: None, Light or Strong, with the user's instructions; off at first, and the settings say where the text goes |
| AI-151 | P2 | A style per app for that, by the app in front (companion) |
| AI-152 | P2 | Music and videos paused while listening |
| AI-153 | P2 | Words, minutes and words a minute, only with the history |
| AI-154 | P1 | A field to practise dictating in |
| AI-155 | P1 | Adding a word to dictation from the palette |
| AI-156 | P1 | Dictating a question to the AI |
| AI-160 | P1 | A new chat after some inactivity (5 minutes at first, always to never), for the chat window and Quick AI |
| AI-161 | P2 | Unused chats go to the archive by themselves after some days; never at first, pinned and unread ones stay |
| AI-162 | P1 | Stop a running answer, keep what came, and send new words at once |
| AI-163 | P1 | Attach a PDF, with the optional `pdftotext` |
| AI-164 | P1 | Attach Word, Excel, PowerPoint and OpenDocument files, with the optional `unzip` |
| AI-165 | P1 | Attachments that are too long are cut, and the card and the model are told |
| AI-166 | P1 | Dictate into the message box (button, Ctrl+M) |
| AI-167 | P2 | Drag a chat to a project; projects in the palette, which start a chat in them |
| AI-168 | P2 | Notes about a project from its chats, off at first |
| AI-169 | P2 | Mark a chat as unread by hand |
| AI-170 | P1 | What Enter does with an answer in the palette: copy, type in, or go on in the chat |
| AI-171 | P1 | In the palette: change the model, answer again with another, older and newer questions |
| AI-172 | P1 | Tab on an empty search opens an empty question; Tab can open the chat window; its hint can be hidden |
| AI-173 | P2 | A `/` menu in the message box for the model, a preset or a command |
| AI-174 | P2 | "Ask AI about ..." goes to the chat that is in use |
| AI-175 | P2 | A preset can keep its chats to one model |
| AI-176 | P2 | Creativity and effort for an AI command |
| AI-177 | P2 | 14 ready-made presets to add |
| AI-178 | P2 | Commands and presets listed by tag |
| AI-179 | P2 | Code lines wrap or not |
| AI-180 | P2 | A button to the page where a service gives out keys, and one to Ollama's site |
| AI-220 | P1 | A page of the browser as an attachment, from "+" in a chat, with Daylayer's browser extension |
| AI-221 | P1 | Ask AI about the page in the browser, from the palette, from a tab's actions or with the extension's button |
| AI-222 | P1 | Summarise the page in the browser |
| AI-223 | P2 | A dictation style by website, off at first |
| AI-224 | P1 | The words in the text box while the user still speaks, or in the pill where the app cannot show them |
| AI-225 | P1 | Choose the speech model: any of Whisper, TinyASR, or a whisper.cpp file of your own |
| AI-190 | P1 | Signing in to MCP servers in the browser (OAuth 2.1 with PKCE), tokens in the keyring |
| AI-191 | P2 | The user's instructions for each MCP server |
| AI-192 | P1 | Which tools and servers one chat may use |
| AI-193 | P1 | Tool: the model asks the user a question, with answers to choose from |
| AI-194 | P2 | Tool: look at the screen, a window or an area; always asks |
| AI-195 | P2 | Tools: installed apps, focus time, past dictations, the selected text |
| AI-196 | P2 | Automations at times written as cron writes them |
| AI-197 | P2 | Automations that go on in an existing chat, and wait while it is busy |
| AI-198 | P2 | "Ask ..." in the palette for each MCP server |
| AI-199 | P2 | Claude Code: a message when it is too old, and more places to find it |
| AI-200 | P2 | Dictation: sounds at the start and the end |
| AI-201 | P2 | Dictation: other sound turned down instead of paused |
| AI-202 | P2 | Dictation: microphones in the user's order |
| AI-203 | P2 | Examples of automations to start from |

## Text from pictures and dictation, as built

- Reading (`app/vision/picture_reader.cpp`, `core/vision/picture_text.cpp`): the picture goes to `tesseract` and `zbarimg` through a pipe. Only text goes straight to the clipboard; anything with a code, or a problem, opens as a page in the palette.
- Places: "Copy text from the screen" (Ctrl+Alt+O at first; the capture overlay in a mode that saves nothing), screenshots, picture files, the clipboard history, the image editor.
- Index (`app/vision/text_index.cpp`): off at first, `~/.local/share/daylayer/picture-text.json`, the newest 1,000 screenshots and the copied pictures. Text of pictures that end with Daylayer stays in memory.
- Dictation (`app/dictation/`, `core/dictation/dictation.cpp`): `pw-record`, then `whisper-cli` or `whisper`, then local tidy rules, then `Dictation::setRewriter()` if one is set, then the text is typed or shown.
- Words while speaking (AI-224, `Dictation::preview()`): when a second of new sound is there and the last look is done, `whisper-cli` reads the last 14 seconds with `--audio-ctx 768` and one guess. What is older than that is kept as it was read. The companion shows the words in the text box as preedit text ([ADR 0047](../adr/0047-unfinished-dictation-in-the-text-box.md)); otherwise the pill shows the last two lines. The text is final only at the end, when Whisper reads the whole recording. Not with OpenAI's `whisper`, which takes too long to start. On 2026-12-29 a look with the base model took about 1 second with English chosen, and 2 with Any (Ryzen laptop, 16 threads, no GPU).
- Not possible: holding a key to talk, or pressing one twice (no key hook, rule 2).
- Microphones: with more than one in the list, `pw-dump` tells which are there before `pw-record` starts. That takes a moment, in which nothing is recorded.
- Turning down (`app/dictation/media_quiet.cpp`, `core/dictation/quiet.cpp`): `wpctl` sets each stream that plays to a fifth of its volume. The old volumes are written to the settings first, and put back when it stops listening or, after a crash, when Daylayer starts again. A volume that the user changed meanwhile stays. An app that plays nothing at that time gets its volume back after a later dictation or start.
- Sounds: two tones that Daylayer computes itself, played with `pw-play`. With loudspeakers the microphone may hear the first one.
- Not built: text around the cursor, one microphone kept ready, pressing Enter afterwards.

## User experience and implementation

Tesseract OCR, whisper.cpp speech worker, ONNX classifier/embeddings/segmentation, optional llama.cpp vision/text model. Models separate signed manifests with provenance, license, hash, size, RAM/VRAM estimate, supported languages; downloads explicit. OCR plus model-generated filename slug, deterministic fallback when low confidence; filter sensitive text from suggested names. AI cannot execute arbitrary commands or rename/move files automatically.

Use the shared palette, keyboard bindings, jobs, artifacts and settings rather than duplicate infrastructure. Show unsupported/permission-required state before the action; the user can disable this module. Export user data in documented formats.

### Answers and chat (AI-040 to AI-055)

Decisions in [ADR 0017](../adr/0017-ai-providers.md). `core/ai` builds requests, reads the streams and keeps the files; `app/ai` has the network, Claude Code, the keyring and the object behind the QML in `app/qml/ai`.

- The default is what is installed: Ollama, else Claude Code, else a server the user added on this computer. A service on the internet is used only when chosen by name.
- Ollama gets a context of 8192 tokens or what the chat needs, up to what the model has and 65,536, because its own default can be smaller and cuts off without saying so.
- The services in the settings were not tried with a key. Which of them have a free tier has to be checked again before each release.
- An answer of more than 2 million characters is cut off, and a request that brings nothing for 5 minutes ends.
- Not there: web search, Codex. Pages of the browser came with AI-220 ([ADR 0035](../adr/0035-browser-extension.md)).

### Attachments, the screen, long chats and memory (AI-080 to AI-097)

Decisions in [ADR 0025](../adr/0025-attachments-screen-and-memory.md). Logic in `core/ai` (`attachment`, `chat_context`, `memory`, `model_info`, `word_diff`), tested in `tests/unit/test_ai.cpp`; the object `Ai` is spread over `app/ai/ai.cpp`, `ai_attachments.cpp`, `ai_models.cpp` and `ai_memory.cpp`.

- Limits: 10 attachments to a message, 200,000 characters each, text files up to 2 MB, pictures up to 20 MB, made smaller to 1568 pixels. PDF and office files: see below.
- A picture goes along only if the model is known to see: Ollama and some services say so, Claude always gets it, for others a button in the list of models decides. Everyone else gets the text that Tesseract reads in it.
- The text of other apps is not read through AT-SPI: apps publish it only while accessibility is on for the whole session.
- Tokens are guessed as three characters each. A service that does not say how much a model can read counts as 128,000 tokens; **Summarise the earlier messages** helps if it has less.
- Creativity is not offered for Claude Code, which has no option for it. `--effort` and `--input-format stream-json` were seen in its help and not tried.
- Quick Fix reads the selection a quarter of a second after the palette opens. An app that hands it over later gives "Select some text".
- Deleted chats stay for 30 days. Delete all chats removes them for good at once.
- Not there: effort and creativity in presets.

### Documents, projects and which chat opens (AI-160 to AI-180)

Decisions in [ADR 0029](../adr/0029-documents-and-project-notes.md). Logic in `core/ai` (`office_text`, `chat_habits`), tested in `tests/unit/test_ai_chats.cpp`; `app/ai/document_text.cpp` runs the programs, `app/ai/ai_chats.cpp` chooses the chat, `app/ai/preset_library.cpp` has the ready-made presets.

- An open chat window keeps its chat. The time counts from the last message or answer.
- Old chats are archived when the chat window opens, not in the background.
- Sheets come as text with tabs, without their names. Dates in them are Excel's numbers. Old `.doc`, `.xls` and `.ppt` files are not read.
- A stopped answer stays in the chat as it was. While older messages are being summarised, the new words wait instead.
- Dictation puts the text in the box and does not send it. It uses the settings of [dictation](#text-from-pictures-and-dictation-as-built), a rewrite by a model included.
- A command from the `/` menu fills the box with its prompt; its own model, effort and output do not count there. What it would ask for stands in brackets.
- A preset that keeps to its model does so only while a model is set for it. An imported preset never does.
- The palette steps through kept chats, not through answers of AI commands, which are not kept.
- The addresses of the key pages are fixed in `app/ai/ai.cpp` and have to be checked before each release, as the services are.
- Not there: attachments saved to a file for the model to read in parts.

### Tools (AI-110 to AI-137, AI-190 to AI-199, AI-203)

Decisions in [ADR 0026](../adr/0026-ai-tools-and-permissions.md), [ADR 0027](../adr/0027-automations-and-daylayer-as-server.md) and [ADR 0030](../adr/0030-mcp-sign-in-and-more-tools.md). `core/ai/tools` has the rules, the protocol and the files without a window or network. `app/ai/tools` has the tools themselves (`built_in_tools`), one answer's calls (`tool_run`), a server's program or address (`mcp_connection`), what the user set (`ai_tools`), `automations` and `tool_server`.

- Tools are used only by a chat that is open in the chat window, where the card can be seen, and by automations. The palette's own answers have none; a question with a known "@" opens the window instead.
- A call goes through one place: read and check the arguments, ask for the verdict at that moment, show the card if needed, run, log. What the card says and what runs come from the same reading of the arguments.
- Calls run one after another. A tool that the user refused is not asked for again in that answer.
- What tools answered is not sent again with the next message; the model sees only its own answer from before.
- A server starts with the first chat that needs it and runs until Daylayer ends or the user stops it.
- `~/.local/share/daylayer/ai/tools.json` has the settings and `tool-log.json` the log, both private. Values of variables, headers and search keys are only in the keyring.
- The sign-in is in `core/ai/tools/oauth.cpp` (what is read and checked) and `app/ai/tools/mcp_sign_in.cpp`. Servers without a description of the protected resource (RFC 9728) cannot be signed in to.
- Cron expressions have five fields of numbers, `*`, lists, ranges and steps; no names and no `@daily`.
- Claude Code has to be 2.1.169 or later, the first with `--safe-mode`. It is looked for in `PATH`, `~/.local/bin`, `~/.npm-global/bin`, `/usr/local/bin` and npm's own folder from `~/.npmrc` or `NPM_CONFIG_PREFIX`; not in the folders of nvm.
- Usage limits of Claude Code are not shown. No documented way was found on 2026-12-22 to read them without a question to the model: `/usage` works only in its own window, and its status line gets them only after an answer.
- Not there: more than one header per server, resources and prompts of servers, a terminal tool, reading web pages, watching skill folders, and tools for Claude Code: no way was found to show that it would reach only Daylayer's own server.

## Acceptance tests

Offline OCR on fixture after model installed; subtitle timestamps valid and editable; noisy audio errors explained; model missing/cancel/CPU fallback; no network inference by default; classification confidence and proposed changes reviewed; do not assert perfect accuracy or redaction.

## Dependencies and platform

See [technology matrix](../07-tech-libraries.md), [platform support](../04-platform-feasibility.md) and [security](../10-security-governance.md). Pin exact dependencies and document capability probes before implementation.

## Smart Files integration

AI-029–034 belong to M5 and provide evidence-rich classification, extraction and retrieval to FIL. Models never move files. Only the FIL planner can commit an explicitly approved plan or a deterministic, narrowly preauthorized rule in M6. See [Smart Files](../16-smart-files.md).
