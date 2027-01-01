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
| [0010](0010-community-extension-store.md) | Community extension store | Accepted |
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
| [0029](0029-documents-and-project-notes.md) | Documents for the AI, notes about a project, and chats that go on | Accepted |
| [0030](0030-mcp-sign-in-and-more-tools.md) | Signing in to MCP servers, and tools that look, ask and start apps | Accepted |
| [0031](0031-encrypted-clipboard-history.md) | Encrypting the saved clipboard history | Accepted |
| [0032](0032-fetching-from-websites.md) | What Daylayer fetches from websites once it is turned on | Accepted |
| [0033](0033-extension-protocol.md) | Extension protocol, version 1 | Accepted |
| [0034](0034-extension-sandbox.md) | A sandbox for extensions | Accepted |
| [0035](0035-browser-extension.md) | An optional browser extension | Accepted |
| [0037](0037-desktops-in-the-companion.md) | GNOME's desktops by mouse, through the companion | Accepted |
| [0038](0038-touchpad-gestures.md) | Touchpad gestures in the companion | Accepted |
| [0039](0039-widgets-on-the-desktop.md) | Widgets on the desktop, and the monitor's numbers in the top bar | Accepted |
| [0040](0040-customising-the-desktop.md) | Customising the desktop | Accepted |
| [0041](0041-pressing-paste.md) | Pressing paste for what the user picked | Accepted |
| [0042](0042-mouse-tools-in-the-companion.md) | Mouse tools in the companion | Proposed |
| [0043](0043-one-media-app.md) | One media app that runs FFmpeg and yt-dlp | Proposed |
| [0044](0044-developer-tools.md) | A window for developers that talks to databases and services | Proposed |
| [0045](0045-keys-while-dictating.md) | Enter and Escape while a dictation listens | Accepted |
| [0046](0046-pasting-one-after-another.md) | Pasting one after another | Accepted |
| [0047](0047-unfinished-dictation-in-the-text-box.md) | Unfinished dictated words in the text box | Accepted |
| [0048](0048-downloading-everything-on-a-page.md) | Downloading everything on a page, with the browser's sign-in | Accepted |
| [0049](0049-moving-the-top-bars-items.md) | Moving the items of the top bar | Accepted |
