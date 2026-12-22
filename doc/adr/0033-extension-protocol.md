# 0033 — Extension protocol, version 1

- **Status:** Accepted
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

[ADR 0005](0005-extension-model.md) decided that extensions are separate programs that speak JSON over stdin and stdout, and that Daylayer draws their pages. This ADR settles the messages, the manifest and how the program is run. The reference for authors is [site/store/protocol.md](../../site/store/protocol.md) and [manifest.md](../../site/store/manifest.md).

## Options

- **A. A tree of interface elements that the extension updates** (Raycast, Vicinae). Rich, but it needs a runtime for each language and many messages.
- **B. JSON-RPC, as MCP has it.** Known, but more ceremony than a page needs.
- **C. Whole pages, one JSON object a line.** Easy to write in any language and to check.

## Decision

Option C.

- **Messages.** Daylayer sends `open`, `query`, `action`, `submit`, `card` and `quit`. The extension answers with a page (`list`, `detail`, `form`), `card`, `error` or `close`, and names the message in `for`. It may also send `toast` and `notify`. An answer to an older question is dropped.
- **Pages.** A page has a name. The same name replaces the page that shows, another name goes on top.
- **Strict.** An unknown field, a wrong type or a broken limit stops the program with a message that names the field. Only titles that are too long are cut. The limits are 1 MB a line, 12 levels, 500 rows and 20 actions.
- **Versions.** The manifest names one protocol number. A manifest for a later number is refused with "needs a newer Daylayer". Because unknown fields are errors, every new field needs a new number.
- **Commands come from the manifest.** The program starts when the user opens a command, or when the palette opens and the user has added its card, at most every five minutes. It is told to quit after two minutes without a page.
- **Limits in time.** It is killed after 30 seconds without an answer, or after more than 200 messages or 16 MB in 10 seconds.
- **Daylayer acts, not the extension.** Copying, opening a link and notifying go through Daylayer, which checks the permission. Copying and opening happen only when the user chooses them.
- **Text is data.** All of it shows as plain text, with hidden characters made visible, except the Markdown of a `detail`. That goes through the same converter as AI answers: no HTML, no pictures, only links that the user clicks.
- **Passwords** are kept in the keyring and sent to the program in `open`. They are never in QSettings, on a command line, in the environment or in the log.

## Consequences

- An extension can be written without a library. Two small ones are in `sdk/`.
- No live updates of a part of a page, no pictures in rows, no reading of the clipboard, and no Raycast extensions. Each can come in a later version of the protocol.
- The host is `app/extensions/`, the checks are `core/extensions/`.
