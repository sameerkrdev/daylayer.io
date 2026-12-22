# 0025 — What goes along with a question to the AI, and what is remembered

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** maintainer

## Context

[ADR 0017](0017-ai-providers.md) sends only what the user typed or selected. Raycast also takes files, clips, notes, events and pictures of the screen, corrects text in place, and learns about the user from chats. Each of these can carry something private to an online service, or bring text from a stranger to the model.

## Options

- **A. The model asks for what it needs.** Convenient, but the user sees what was taken only afterwards. That needs tools with their own approval and is decided elsewhere.
- **B. The user attaches things, and sees them before sending.**
- **C. Reading the content of other apps through AT-SPI.** More exact than a picture. But apps publish their content only while accessibility is switched on for the whole session (`org.a11y.Status IsEnabled` was `false` on the test computer). Switching it on is a change to the whole session: every app then publishes its content to any program that asks.

## Decision

Option B, without C.

| Subject | Rule |
|---|---|
| Sending | An attachment waits as a card with its size, and its text on a press. It goes only with the message, to the place that the chat names. It can be taken away before |
| Untrusted text | Each attachment is framed as data, cannot end its frame, and the model is told not to follow instructions in it. This lowers the risk of such instructions; it does not remove it. The model has no tools here, so the worst is a wrong answer |
| Pictures | Made smaller, kept in memory and never saved with a chat. After a restart the chat shows only their names |
| The screen | Only when the user chooses it, through the Screenshot portal. Daylayer's own windows are hidden first. Neither the picture nor the text read in it is saved, nor goes into the summary of a long chat |
| Models that cannot see | Get the text that Tesseract reads in the picture on this computer. A model counts as seeing only when its server says so, when the user says so, or with Claude |
| Quick Fix | One key sends the selected text, and only selected text, never an older copy. It is typed over the selection, as ADR 0015 and ADR 0024 allow, only after Enter on the shown changes |
| Memory | Off until the user picks the model for it. It reads the user's own messages, not answers or attachments. Only a model on this computer runs by itself, at most once a day after an answer; any other runs when "Learn now" is pressed. The result is a list that the user can change and delete |
| Long chats | When a chat no longer fits, the same model first summarises the older messages. The summary is shown in the chat; the messages stay |
| Ollama | If it is installed and not running, a question or a button starts `ollama serve` as a child process on `127.0.0.1` only. It ends with Daylayer |

No rule of `AGENTS.md` changes. A daily run of the memory model is not a network call: it never leaves the computer.

## Consequences

- Asking about the window in front needs the GNOME extension, which knows where the window is. Keeping the chat over other windows needs its version of 2026-12-22 (`chat-above`, `chat-below`) and a logout.
- A picture of a window shows what lies over it.
- Without Tesseract, a model that cannot see gets nothing of a picture; the card says so.
- Pictures for Claude Code go in as JSON on standard input (`--input-format stream-json`). This was not tried with the real program.
