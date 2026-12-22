# 0026 — Tools for the AI, and who allows them

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

The maintainer wants the chat to use tools: Daylayer's own (files, notes, calendar and so on), MCP servers, skills and web search. [ADR 0017](0017-ai-providers.md) said "no tools for any model". This one replaces that sentence and leaves the rest of ADR 0017 as it is.

The danger is known. A model cannot tell the user's words from words in a file, a web page, a clip, an invitation or a tool's answer. Whoever wrote such a text can ask the model to read something private and send it away, or to change something. No filter finds all of these texts, and a better prompt does not stop them. So the limits have to be in Daylayer's code, outside the model.

## Options

- **A. No tools.** Safe, and not what was asked for.
- **B. Trust the model with what the user turned on.** Pleasant to use. One hostile calendar invitation is enough to lose data.
- **C. Tools with limits that the model cannot change:** each is off at first, what it may touch is fixed in code, and the user sees and allows every step that changes or sends something.

## Decision

Option C.

**Off until turned on.** One switch for everything here (tools, servers, automations, Daylayer as a server), and one for each tool. A tool of an MCP server is off too, also one that a server adds later. When a server changes the description, arguments or kind of a tool, that tool is off again until the user turns it on: a server must not get a permission for one thing and use it for another.

**Kinds.** Each tool has one kind, given in Daylayer's code:

| Kind | What it is | Asks |
|---|---|---|
| Reads | Daylayer's own tools that only look | No, once it is on |
| Changes | Adds a note, sets a reminder, places a window, a safe system setting | Every time, unless always allowed |
| Sends | Leaves this computer, such as a web search or a link | Every time |
| Runs | Anything else an outside program does | Every time |

No tool of Daylayer's deletes anything, runs a command, or closes a window. A tool of an MCP server is never of the first kind: it asks. It counts as "changes" only when the server runs on this computer and says itself that the tool only reads and stays on this computer. That is the server's own word, so it only allows the user to say "always", and nothing by itself. All other MCP tools are "runs" or "sends".

**The card.** It names the tool and where it comes from, and lists each argument in full, as plain text. Characters that cannot be seen or that turn the reading direction are written out as `‹U+202E›`. What the card shows is what runs: the same values, read once. No button of it has the keyboard when it appears, and the buttons do nothing for the first moment, so that a key or a click meant for something else allows nothing. Refusing is always possible, and a tool that was refused is not offered again during that answer.

**"Always allow"** is for one tool, only of the kind "changes". It does not count in a chat that holds text from outside (a file, a clip, a note, an event, a web page, a server's answer, attached files): there Daylayer asks again, because that text may be what asks for the change.

**What no tool gets.** Passwords, the keyring and environment variables. Copies that a password manager marks as secret never reach the clipboard history, so no tool sees them; random passwords made in the calculator are left out. Files only inside folders the user chose for this: links are resolved before the check, and the file that was really opened is checked again. Folders and files whose names start with a dot, and names that usually hold keys (`id_rsa`, `*.pem`, `*.kdbx` and so on), are refused even inside a chosen folder. A folder to choose must be in the home folder or on a mounted drive, and not hidden.

**Limits.** At most 8 rounds and 20 tool calls for one answer. A tool's answer is cut at 20,000 characters. It goes to the model marked as data that is not from the user.

**The log.** Every call is listed in Settings, with its arguments and how it ended, also refused ones. What a tool answered is not in it. The chat shows the steps of each answer. The log is saved in a private file, or kept in memory only when saving chats is off.

**MCP servers.** Daylayer starts a program on this computer with a list of arguments, never through a shell (rule 3 stays as it is), in an empty folder, with a short fixed environment and the variables the user added. Values of those variables, and the header of an HTTP server, are in the keyring. HTTP needs https, except on this computer; redirects are not followed. An imported `mcpServers` file is shown first: program, arguments, variable names and address. Nothing starts before the user adds the server. A server cannot ask Daylayer for anything: requests for a model's answer, for files or for the user's input are refused. OAuth is left out for now.

**Skills** are folders the user names. Daylayer only reads them. A skill is text that tells the model how to do something; it gives no permission.

**Which chats.** Tools work only in the chat window, where the card can be shown, and in automations ([ADR 0027](0027-automations-and-daylayer-as-server.md)). Questions in the palette and AI commands have none.

**Claude Code** stays without tools. Its flags to allow only one MCP server were not shown to keep out everything else the program can do, now and after its next update.

## Consequences

- Reading tools do not ask. With a model on the internet, what they read goes to that service. The chat says which one it is.
- What stays possible: a text from outside can make the answer wrong or make the model read more of what is turned on. It can also put private text into the arguments of something that sends; the card shows it, and a user who presses Allow without reading sends it. A link in an answer can carry text too; it opens only after a click and shows its address first.
- An MCP server is a program with all rights of the user. The card guards what the model asks of it, not what the program does by itself. Settings says so before it is added.
- Other programs of the same user can change Daylayer's files, as they can change everything else of the user's.
- Many small models use tools badly or not at all. Daylayer says so when a server refuses the request.
- Tested with stand-in servers only.
