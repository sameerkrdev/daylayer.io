# 0027 — Automations, and Daylayer as an MCP server

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

Two parts of the AI tools act while nobody looks at the chat window: prompts on a schedule, and other programs such as Claude Code that ask Daylayer for the user's notes or clips. [ADR 0026](0026-ai-tools-and-permissions.md) assumes a user who sees the card. Rule 5 in [AGENTS.md](../../AGENTS.md) allows no network request that the user did not start.

## Options

- **Automations: none, cron, or inside Daylayer.** Cron needs a way to run a chat without the app, and to keep keys there. Inside Daylayer they run only while it runs.
- **Server over HTTP on this computer, or over standard input and output.** HTTP is open to web pages and other users of the computer unless it has tokens and checks. With standard input and output the other program starts `daylayer mcp` itself.
- **What the server offers: everything, or only what reads.**

## Decision

**Automations** run inside Daylayer, while it runs. The user writes the prompt, the times and the model. That schedule is the user's request in the sense of rule 5: the form says where the text goes. If the text would go elsewhere at the time of a run, because the model in Settings changed, it does not run and says so.

- Runs missed while Daylayer or the computer was off become one run.
- An automation has Daylayer's reading tools that are on. The user can add tools that change or send, by name, for that one automation. Those still follow ADR 0026: what needs a card waits for it in the chat, with a notification, for at most an hour. Then it counts as refused.
- The result is a chat and a notification. The notification has no text of the answer.

**`daylayer mcp`** passes lines between standard input and output and a socket of the running app, `$XDG_RUNTIME_DIR/daylayer/mcp.sock`. The socket exists only while the user has this on. Only the same user can connect, checked as for the other socket ([ADR 0003](0003-process-model.md)).

- It offers only tools that read, each with a switch of its own that is off at first, apart from the switch for Daylayer's own chat.
- Files, clips and everything else have the limits of ADR 0026. Calls are in the same log, with the name the other program gives itself. That name proves nothing.
- It never offers tools of other MCP servers or skills.

## Consequences

- No rule changes. Rule 5 is read as above.
- Any program of the user's can start `daylayer mcp` and get what is shared. Such a program can already read the user's files; the clipboard history in memory and the calendar are new to it. The settings page says so.
- What another program does with the answers, and to whom it sends them, is out of Daylayer's hands.
- Changes from other programs would need a card in a window of its own. Left for later.
