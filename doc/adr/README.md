# Architecture decision records

An ADR records one significant decision: the stack, a storage format, an IPC protocol, a license, a security boundary. Anyone may propose one by pull request.

1. Copy [template.md](template.md) to `NNNN-short-title.md` with the next free number.
2. Set status to `Proposed` and open a pull request.
3. The maintainer accepts or rejects it. Accepted ADRs are not edited later; a new ADR supersedes them.

| ADR | Title | Status |
|---|---|---|
| [0001](0001-stack.md) | Native UI and core stack: C++20 + Qt 6 QML | Accepted |
| [0002](0002-license.md) | Project license: GPL-3.0-or-later | Accepted |
| [0003](0003-process-model.md) | Process model: one resident app process plus helpers | Accepted |
| [0004](0004-gnome-companion-extension.md) | Optional GNOME companion extension | Accepted |
| [0005](0005-extension-model.md) | Third-party extension model | Accepted |
| [0006](0006-software-rendering.md) | Software rendering for the resident process | Accepted |
| [0007](0007-capture-and-recording-engine.md) | Capture UI and recording engine: own overlay, PipeWire + FFmpeg libraries | Accepted |
| [0008](0008-recording-toolbar-x11.md) | Recording toolbar as a separate X11 process | Accepted |
| [0009](0009-companion-windows-and-clipboard.md) | Windows and clipboard through the GNOME companion | Proposed |
| [0010](0010-community-extension-store.md) | Community extension store | Proposed |
| [0011](0011-webcam-and-sound.md) | Webcam and sound in recordings | Proposed |
| [0012](0012-features-as-extensions.md) | Every feature is an extension, few are on at first | Accepted |
| [0013](0013-scrolling-through-the-portal.md) | Scrolling for screenshots through the RemoteDesktop portal | Accepted |
| [0014](0014-shortcuts-through-the-companion.md) | Global shortcuts set in Daylayer, through the companion | Proposed |
| [0015](0015-typing-through-the-input-method.md) | Typing an emoji or a clip through GNOME's input method | Accepted |
| [0016](0016-session-save-and-restore.md) | Saving the session and bringing it back after login | Proposed |
| [0017](0017-ai-providers.md) | AI answers from the model the user chooses | Accepted |
| [0022](0022-local-reading-and-dictation.md) | Reading pictures and dictation with optional local programs | Accepted |
| [0023](0023-snippet-expansion.md) | Expanding snippets as their keyword is typed | Accepted |
| [0024](0024-typing-answers-and-translations.md) | Typing answers, translations and snippets into the app | Accepted |
| [0025](0025-attachments-screen-and-memory.md) | What goes along with a question to the AI, and what is remembered | Accepted |
| [0026](0026-ai-tools-and-permissions.md) | Tools for the AI, and who allows them | Accepted |
| [0027](0027-automations-and-daylayer-as-server.md) | Automations, and Daylayer as an MCP server | Accepted |
| [0028](0028-tiling-in-the-companion.md) | Tiling and layouts through the companion | Accepted |
