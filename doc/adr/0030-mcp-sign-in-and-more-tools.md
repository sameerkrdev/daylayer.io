# 0030 — Signing in to MCP servers, and tools that look, ask and start apps

- **Status:** Accepted
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

[ADR 0026](0026-ai-tools-and-permissions.md) left OAuth out, and many MCP servers on the internet take nothing else. It also says that no tool runs a program and that a server or model cannot ask the user for input. The maintainer now asks for a sign-in in the browser, for a tool that asks the user a question, one that opens apps and one that looks at the screen. [ADR 0027](0027-automations-and-daylayer-as-server.md) let automations write only into new chats.

This ADR widens those two. All their other limits stay.

## Options for the sign-in

- **A. Only tokens in a header.** Safe and simple, but several large services give no such token.
- **B. A page inside Daylayer.** It would see the user's password, needs a web engine, and RFC 8252 advises against it.
- **C. The user's own browser, with OAuth 2.1 as the [MCP specification of 2025-06-18](https://modelcontextprotocol.io/specification/2025-06-18/basic/authorization) asks for it.**

## Decision

Option C for the sign-in, and new tools inside the kinds of ADR 0026.

**Steps.** Nothing starts before the user presses **Sign in** at one server. Daylayer then asks that server who signs people in and reads that issuer's description. It shows the host that the browser will open, the other hosts it will contact, and the rights that are asked for. Only the second button registers Daylayer and opens the browser. The specification's well-known addresses are tried in the order that its version of 2025-11-25 gives.

**What is checked** (`core/ai/tools/oauth.cpp`):

- Every address is https. This computer is allowed only when the server, or the issuer, is on it too.
- The server's description is read only from the server itself, and must name the server or a folder above it. A server cannot get a token for another one.
- The issuer's description must name exactly the issuer that was asked for, and must offer PKCE with S256. Without it there is no sign-in.
- Its sign-in, token and registration addresses may be on other hosts, because the issuer itself names them. Those hosts are shown.
- Redirects are never followed. Replies are limited in size and time.
- The browser comes back to `127.0.0.1`, on a random port that is open only during the sign-in and for five minutes at most. An answer counts only once, with the right path and `state`, and with the right `iss` if there is one (RFC 9207).
- The `resource` goes along with every request for a token (RFC 8707).

**The client.** Daylayer registers itself anew at each sign-in when the issuer offers that. Otherwise the user types a client ID. There is no field for a client secret.

**Tokens** are only in the keyring, with the address they are for. A stored token is not used for a server whose address has changed. They go in the `Authorization` header to that server, and the refresh token only to the issuer's token address. They are renewed a minute early, or once after a refusal. They are never logged, and what a server says when it refuses is not shown, because it may repeat one. **Sign out** deletes them. It does not tell the issuer, so a copy that someone else has stays valid until it ends.

**Per server and per chat.** The user can write instructions for a server; only the user writes them, never the server. A chat can be kept from groups of tools and servers. That only takes away: what is off in Settings stays off, and what asks still asks.

**The question tool** shows the model's question and up to eight answers as plain text. The card says that an answer allows nothing. An answer counts as the user's own words, so it does not mark the chat as holding text from outside. MCP servers still cannot ask the user anything, and `daylayer mcp` does not share this tool.

**Starting apps** is an exception to "no tool runs a program". The model can name only an installed app from the desktop's own list, without a file or an argument. The kind is "runs", so it asks each time and can never be allowed for always. Apps that a focus time blocks stay blocked.

**Looking at the screen** takes the same way as "Ask AI about the screen" ([ADR 0025](0025-attachments-screen-and-memory.md)). Its kind is "sends", so it asks each time and can never be allowed for always. It is offered only to models that can see. The picture is not saved, and is marked as data that is not from the user.

**Dictations and the selected text** are read-only tools, off at first like all others. Past dictations can be read only while the user keeps a history of them.

**Automations** can go on in a chat that the user chose. The chat's model answers. As before, an automation does not run and turns itself off if its text would go elsewhere than when it was saved. It waits while that chat answers, has a message waiting or has something attached.

**No token for each program that uses `daylayer mcp`.** It would look like protection without being one. Only programs of the same user can connect. Such a program can read the configuration of another one, and so its token, or start `daylayer mcp` in the same way. What protects is what exists: it is off at first, has a switch for each tool, shares only tools that read, and logs each call with the name the program gives.

## Consequences

- Daylayer contacts the issuer that an MCP server names, after the user pressed **Sign in** and before the host is shown. It sends no user data then.
- A hostile server can name an issuer of its own that looks like a known one. The host is shown in its plain form, so that letters that only look alike can be seen. The user has to read it.
- Another program of the same user can read the keyring while it is unlocked, as with all keys (ADR 0017).
- Servers that follow only the older specification of 2025-03-26, without a description of the resource, cannot be signed in to.
- A model can ask many questions. The limit of 20 calls for an answer counts them.
- The pure parts have unit tests, and so has the renewal, against stand-ins. No real server or issuer was tried.
