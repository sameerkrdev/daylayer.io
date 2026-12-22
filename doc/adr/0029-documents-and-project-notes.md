# 0029 — Documents for the AI, notes about a project, and chats that go on

- **Status:** Accepted
- **Date:** 2026-12-22
- **Deciders:** maintainer

## Context

[ADR 0025](0025-attachments-screen-and-memory.md) lets the user attach text and pictures, and has a model note facts about the user. Three things were left out: PDF and office files, notes about a project, and going on with the last chat instead of a new one. Documents often come from strangers. An archive of a few kilobytes can unpack to gigabytes.

## Options

- **A. Read documents in Daylayer**, with Poppler and a zip library. Two new dependencies, and a mistake in reading a hostile file happens inside the resident process.
- **B. Write a small zip reader.** No dependency, but unpacking hostile data ourselves is the part that goes wrong.
- **C. Run `pdftotext` and `unzip`, if they are installed**, and read the XML with Qt's reader.

## Decision

Option C.

- The programs get an argument list, never a command line. The document is passed as a link with a fixed name in a private temporary folder, because `unzip` takes a name such as `a[1].docx` for a pattern. They write to a pipe, nothing is unpacked to the disk.
- Limits: files up to 20 MB, 8 MB of what comes out of a program, 30 seconds, 1 million characters read out of the XML, and 200,000 that go along. When a limit is reached the program is stopped. The card and the text for the model both say that it was cut.
- Of an archive only the parts with text are asked for. Document types and entities in the XML are not followed. Comments and deleted text are left out.
- A document is an attachment like any other: it is data, the user can read it before sending, and "Always allow" for a tool does not count in a chat that has one ([ADR 0026](0026-ai-tools-and-permissions.md)).
- Notes about a project follow the rules of the memory in ADR 0025: off until the user chooses a model, only the user's own words are read, by itself only with a model on this computer and at most once a day, otherwise when the user presses **Learn now**. They are shown and can be changed. They are sent as data with each message in that project, and count as text from elsewhere for tools.
- The chat window and an empty question in the palette open with the last chat for 5 minutes, which the user can change. What goes along with a message is then that whole chat. A question typed in the search always starts its own chat, so that nothing older goes along unseen.
- "Send to AI" puts something on the message of the open chat. Nothing is sent before Enter.
- The prompt of an AI command chosen with `/` goes into the message box and is not sent. The chat counts as one with text from elsewhere.

No rule of `AGENTS.md` changes.

## Consequences

Without the programs a document is refused, and the message names what to install. Scans have no text; the message says to attach a picture. Old `.doc`, `.xls` and `.ppt` files are not read. Slides and sheets carry no numbers, and dates in sheets appear as Excel's numbers. The programs run with the user's rights and without a sandbox of their own.
