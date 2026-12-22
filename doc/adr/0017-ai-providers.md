# 0017 — AI answers from the model the user chooses

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

AI answers came from one of two command line programs, one question at a time. The maintainer wants a chat, a streamed answer in the palette and the user's own AI commands, without a paid AI subscription being needed. That takes network requests to a server the user names, keys for some of them, saved chats, and a way to put an accepted answer into the app the user came from. The last one is synthetic input, which hard rule 2 in [AGENTS.md](../../AGENTS.md) allows only within the limits of [ADR 0015](0015-typing-through-the-input-method.md).

## Options

- **A. Command line programs only.** No network code and no keys in Daylayer. No free service, no LM Studio or llama.cpp, and Ollama's program hides errors and model details.
- **B. One client per vendor.** Best use of each service; a lot of code to keep up with.
- **C. Ollama's API, the OpenAI-compatible API that most servers and services speak, and Claude Code.** Three small readers of streamed text.

For keys: a file of our own (rejected: plain text), libsecret (a new dependency), or the Secret Service over D-Bus with Qt, which is what libsecret speaks.

Codex CLI was looked at again. `codex exec` has a read-only sandbox, but there the model can still read files and run commands, and no way was found to show that it has no tools. It stays out.

## Decision

Option C, in `core/ai` (requests and reading the stream) and `app/ai` (network, processes, keys, chats).

- **Off until turned on**, as every extension that uses the network ([ADR 0012](0012-features-as-extensions.md)). A request is made only when the user asks, tests a provider, looks for models or downloads one. The place the text goes to is shown before it is sent. The default never picks a service on the internet that the user added: such a model has to be chosen by name.
- **Where it goes** is worked out from the address, never from the name the user gave it. Ollama models that run on Ollama's servers are told apart by their name (`-cloud`).
- **Plain http only to this computer** (loopback addresses). Everything else needs https. Redirects are not followed, so neither the text nor the key goes to an address the user did not set. The system's proxy is not used for loopback.
- **Keys** are kept in the desktop's Secret Service, by server, or stay in an environment variable whose name the user sets. They are sent only in the request's header, and never written to settings, chat files, logs or a command line. The Secret Service session is "plain": the key crosses the user's own session bus unencrypted, as it does with other simple clients.
- **Claude Code** runs without tools, MCP servers, saved sessions or the user's settings, in an empty folder. The text goes in on standard input, not in its arguments.
- **No tools for any model.** Answers are untrusted text: Markdown without HTML, pictures replaced by their description, only http, https and mailto links, which open when clicked and show their address first.
- **Chats** are JSON files that only the user can read, in `~/.local/share/daylayer/ai`. Saving can be turned off. AI commands are not saved.
- **Imported AI commands and presets never bring a model along**, so a file from elsewhere cannot choose where text goes.
- **Typing an answer: rule 2 gets one more use of ADR 0015.** An AI command can be set to "Type in". The answer is shown first; only Enter on the finished answer sends it through the companion's input method, to the window that had the keyboard. It is never typed by itself or while it arrives. Line breaks at the end are cut off, since one would run a command in a terminal. The answer is copied too, for apps that do not take it.

## Consequences

- An answer with line breaks inside it can still run commands when typed into a terminal. The user sees the text first; the settings page says what "Type in" does.
- The user's account with a service, its price and what it does with the text are between them. Free tiers change; Daylayer gives no numbers.
- A server on this computer can pass text on. Daylayer can only say which address it goes to.
- The OpenAI-compatible API differs a little between services. Only stand-in servers were used in tests: no request with a real key was made, and Ollama itself was not tried.
- All other synthetic input stays forbidden.
