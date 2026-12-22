---
description: Ask an AI, chat with it, and let it work on your text. No subscription needed.
icon: sparkles
---

# Ask AI

Turn on **AI answers** in Settings first. Then type `ask` and your question, press **Tab** on any search, or open **AI chat** from the palette.

Daylayer has no AI of its own and sells none. You choose who answers:

| Who | Where your text goes | Cost |
|---|---|---|
| [Ollama](https://ollama.com) | Nowhere, unless you pick one of its cloud models | Free |
| Another server on your computer, such as LM Studio or llama.cpp | To that program | Free |
| [Claude Code](https://claude.com/claude-code) | To Anthropic, with your own account | Your plan |
| A service with your own key, such as OpenRouter, Groq or Gemini | To that service | Some have a free tier |

Every row and every chat says where the text goes before you send it. The AI has no tools: it cannot read your files, see your screen or run commands. Answers can be wrong.

## In the palette

The answer appears as it is written.

| Key | What it does |
|---|---|
| **Enter** | Sends what you typed as a follow-up, or copies the answer when you typed nothing |
| **Ctrl+J** | Goes on in the chat window |
| **Ctrl+R** | Answers again |
| **Ctrl+N** | A new question |
| **Esc** | Stops the answer, then closes it |

## The chat window

Your chats are on the left. Search them, give them a name, pin or delete them. Under the message box you choose the model and a preset.

**Enter** sends and **Shift+Enter** starts a new line. **Ctrl+N** starts a chat, **Ctrl+F** searches, **Ctrl+R** answers again, **Esc** stops.

Chats are saved on this computer, in files that only you can read. Turn that off, or delete them all, in **Settings**, **AI answers**.

## AI commands

Select text in any app, open the palette and choose a command such as **Fix spelling and grammar**. You see the text it will send and where, and **Enter** sends it. **Ctrl+T** lists all commands for the selected text.

Make your own in Settings. `{selection}` stands for the selected text, `{clipboard}` for the copied text, and `{argument name="language"}` asks you first. Each command can have its own model and its own keys. The answer is shown, copied, or typed into the app you were in after you press **Enter** on it. Typing needs the [GNOME extension](../get-started/gnome-extension.md).

You can export your commands and presets as a file and import others. An imported command never brings a model with it, so it cannot decide where your text goes.

## Keys for services

Paste a key in Settings and it is kept in your desktop's keyring. Or give the name of an environment variable that holds it.

{% hint style="info" %}

New and not tested by hand yet. Ollama and the online services were tried only against a stand-in.

{% endhint %}
