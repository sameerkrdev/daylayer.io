# Security, privacy and open-source governance

Local-first means content stays on device unless the user intentionally invokes a network action. No account, advertising, mandatory telemetry or paywall. No root service or shell extension dependency; the optional GNOME companion extension only forwards events and holds no data. The app source, module SDK, build scripts and official core utilities must be publicly available under OSI-approved license(s).

## Threat model

| Asset/attack | Controls |
|---|---|
| Clipboard contains passwords, tokens or personal data | Opt-in persistent history, pause, retention/size caps, exclude sensitive MIME hints where available, never guarantee perfect detection, clear history/index/thumbnails, avoid logging |
| Screen/audio captures sensitive content | Portal consent for screens, webcam and microphone off until the user turns them on, visible recording indicator, stop on session close/lock where signals permit, no background covert capture, user review before share |
| OCR/redaction leaks text or metadata | Redaction export flattening with irreversible pixel removal; remove relevant metadata, do not reuse original OCR index for redacted derivative; warn editable projects contain source |
| Malicious files/media | Resource limits, bounded decoding, worker isolation, no untrusted execution, safe preview, security patches |
| Downloader/automation command injection | Strict typed argv, allow URL schemes, no shell interpolation, explicit output directory, sanitize names, no DRM/access-control bypass, no automatic credential extraction |
| File rename/move/destruction | Preview, conflict/symlink checks, no overwrite default, journal + undo, trash rather than delete, confirmation for irreversible operations |
| IPC from other users or rogue processes | Per-user socket permissions, peer credential validation, schema validation, action-level checks; same-user boundary is not a full sandbox |
| Plugins/scripts with broad permissions | No arbitrary plugins in P0; capability manifest, explicit consent, process isolation, bounded filesystem/network, disable/uninstall; do not claim sandbox until tested |
| AI provider keys and chats ([ADR 0017](adr/0017-ai-providers.md)) | Keys in the Secret Service or an environment variable, never in settings, logs or arguments; https except to this computer, no redirects; the destination shown before sending; chats in files only the user can read, saving can be turned off; answers load nothing |
| AI hallucinations or prompt injection | Treat model output as untrusted data; no automatic command execution or file changes, validate proposed actions, require review for risky steps |
| The AI's tools, MCP servers and `daylayer mcp` ([ADR 0026](adr/0026-ai-tools-and-permissions.md), [ADR 0027](adr/0027-automations-and-daylayer-as-server.md)) | Everything off at first; a card with the exact action for each change, sending or server call; "always" only for changes, and not in chats with text of others; a server's tool that changed is off again; files only in chosen folders after links are resolved, without hidden files and names of keys; programs by argv with a chosen environment; limits and a log. Reading tools do not ask, so what they read goes to the chosen model |
| Supply-chain/model compromise | Signed updates, hashes and model manifest provenance, SBOM, vulnerability scans, opt-in network and rollback path |

Encryption at rest optional after threat analysis: system keyring and encrypted database/artifacts where supported; do not claim secure erase on SSDs or protection from malware running as same user. Credentials never in logs/config plaintext. Clear sensitive data and indexes on explicit request, explain backups and retention. User data export/delete and import conflict handling. Crash logs local with sanitized paths/content and opt-in sharing.

## License and governance

App source is GPL-3.0-or-later ([ADR 0002](adr/0002-license.md)); contributions use a DCO sign-off, no CLA. Dependency compatibility review is still required; Qt terms vary by module. Separate model assets, fonts, icons and optional binary redistribution licenses. Use SPDX headers, third-party notices, SBOM, reproducible build instructions, CONTRIBUTING, CODE_OF_CONDUCT, SECURITY reporting address, public issue templates and ADRs. No automatic relicensing of upstream code. No use of proprietary app logos as Daylayer identity. Community donations and sponsorship can fund maintenance without paywall. External proprietary hardware drivers may remain optional OS dependencies; do not represent them as open-source Daylayer code.

## Smart Files controls

Folder grants separate reading/indexing from writing. No root, system directories, source repositories, hidden secrets, symlink traversal, automatic cloud hydration or model-driven filesystem writes. Explicitly approved deterministic rules may automate same-volume no-clobber rename/move within grants after M6 tests; all AI suggestions and risky/cross-volume operations require review. Never auto-delete; cleanup only proposes or moves to user-approved review locations. One exception (user decided 2026-12-11): FIL-065 may move old screenshots to the Trash. It is off by default, covers only screenshots taken after it was turned on, skips starred ones, writes to the journal and never empties the Trash. Journal before mutation, verify identity and conflicts at commit and undo; report external edits and partial recovery. Treat document text as prompt injection input, never instructions. Scope and purge OCR text, transcripts, embeddings, caches and evidence on revoke. Avoid private data in names/notifications/logs; no hidden network inference.
