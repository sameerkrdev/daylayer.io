---
description: Ask an AI, chat with it, and let it work on your text. No subscription needed.
icon: sparkles
---

# Ask AI

Turn on **AI answers** in Settings first. Then type `ask` and your question, press **Tab** on what you typed, which asks it at once, or open **AI chat** from the palette.

Daylayer has no AI of its own and sells none. You choose who answers:

| Who | Where your text goes | Cost |
|---|---|---|
| [Ollama](https://ollama.com) | Nowhere, unless you pick one of its cloud models | Free |
| Another server on your computer, such as LM Studio or llama.cpp | To that program | Free |
| [Claude Code](https://claude.com/claude-code) | To Anthropic, with your own account | Your plan |
| A service with your own key, such as OpenRouter, Groq or Gemini | To that service | Some have a free tier |

Every row and every chat says where the text goes before you send it. At first the AI gets only what you write and what you attach. It can use your notes, files or calendar only with the [tools](ai-tools.md) you turn on. Answers can be wrong.

## In the palette

The answer appears as it is written.

| Key | What it does |
|---|---|
| **Enter** | Sends what you typed as a follow-up. When you typed nothing, it types the answer into the app you were in, or copies it without the [GNOME extension](../get-started/gnome-extension.md) |
| **Ctrl+K** | All actions, also while the answer is still coming |
| **@**, **/** | A tool; a model, a preset or an AI command |
| **Ctrl+U** | Attaches something |
| **Ctrl+J** | Goes on in the chat window |
| **Ctrl+R** | Answers again |
| **Ctrl+N** | A new question |
| **Ctrl+Shift+M** | Changes the model |
| **Ctrl+Shift+R** | Answers again with another model |
| **Ctrl+[**, **Ctrl+]** | An older question, a newer one |
| **Ctrl+M** | Dictates, when [dictation](dictation.md) is on |
| **Ctrl+Shift+Enter** | Stops the answer and sends what you typed |
| **Esc** | Stops the answer, then closes it |

**Tab** on an empty search opens an empty question. For 5 minutes it goes on with your last chat, then it starts a new one. In Settings you choose that time, what **Enter** does with an answer (copy it, type it into your app, or go on in the chat window), and whether **Tab** opens the chat window instead.

## Attach something

Press **Ctrl+U**, or drop a file on the chat window. You can attach a text file, a PDF, an office document or a picture, [the page in your browser](browser.md#ask-the-ai-about-a-page), a note, something you copied, a calendar event, selected text, or a picture of the screen. The palette also has commands such as **Ask AI about an area of the screen**, which you can give keys.

Each thing waits as a card. Press the card to read what will be sent, or take it away. Nothing leaves your computer before you send the message.

- Pictures are not saved with the chat. Pictures of the screen never show Daylayer's own windows.
- Some models cannot see pictures. They get the text in the picture, if [Tesseract](https://github.com/tesseract-ocr/tesseract) is installed.
- A PDF needs the program `pdftotext`, and Word, Excel, PowerPoint or OpenDocument files need `unzip`. Daylayer tells you when one is missing. A scanned PDF has no text: attach a picture of the page.
- Long texts are cut at 200,000 characters, and the card says so.
- Asking about the window in front needs the [GNOME extension](../get-started/gnome-extension.md).

## Quick Fix

Give **Quick Fix the selected text** a key in Settings. Select text anywhere and press it: the text is sent to your model at once and comes back corrected, with the changed words marked. **Enter** types it over your selection, or copies it without the GNOME extension.

## The chat window

Your chats are on the left: projects, pinned ones, then the rest by date. Search them, and right-click one, or press **Ctrl+K**, to give it a name, pin, archive or delete it. Deleted chats can be restored for 30 days. **Ctrl+.** opens the settings of the chat at the right: the model, a preset, how long the model thinks and how creative it is.

| Key | What it does |
|---|---|
| **Enter**, **Shift+Enter** | Sends, starts a new line. Settings can make it **Ctrl+Enter** to send |
| **Ctrl+N** | A new chat |
| **Ctrl+F**, **Ctrl+Shift+F** | Finds in the chat, or among the chats |
| **Ctrl+1** to **Ctrl+9** | Opens one of the first nine chats |
| **Ctrl+R** | Answers again |
| **Ctrl+U** | Attaches something |
| **Ctrl+M** | Dictates into the message box |
| **Ctrl+Shift+Enter** | Stops the answer and sends at once |
| **Ctrl+Shift+D** | Marks the chat as unread and leaves it for later |
| **/** | A model, a preset or an AI command |
| **Ctrl++**, **Ctrl+-**, **Ctrl+0** | Larger, smaller or usual text |
| **Esc** | Stops the answer, or closes the window when nothing is open or typed |

You can write the next message while an answer is still coming. **Enter** sends it afterwards; a setting can make it stop the answer instead. **Ctrl+Shift+Enter** stops the answer, keeps what is there and sends your words at once, for example "shorter, and only for Ubuntu". When a chat gets too long for the model, its older messages are summarised first, and you can read the summary at the top.

Chats are saved on this computer, in files that only you can read. Turn that off, or delete them all, in **Settings**, **AI answers**.

Start `/` in an empty message box to choose without the mouse. For example, `/fix` and **Enter** fills the box with the prompt of **Fix spelling and grammar** and your selected text. Read it, then send it.

## Projects

A project keeps chats together, with instructions and text files. Make one in Settings, then drag a chat from the list onto it, or type its name in the palette to start a chat in it. It can also keep notes from its chats: turn that on in the project by choosing a model. It works like **Learn from your chats** below.

## AI commands

Select text in any app, open the palette and choose a command such as **Fix spelling and grammar**. You see the text it will send and where, and **Enter** sends it. **Ctrl+T** lists all commands for the selected text.

Make your own in **Settings**, **AI answers**, **AI commands**. Alias and hotkey are in the row of each. `{selection}` stands for the selected text, `{clipboard}` for the copied text, and `{argument name="language"}` asks you first. Each command can have its own model, creativity, thinking time and keys. The answer is shown, copied, or typed into the app you were in after you press **Enter** on it. Typing needs the [GNOME extension](../get-started/gnome-extension.md).

**Presets** are instructions for a whole chat. Settings has ready-made ones to add, such as **Meeting notes** or **Linux terminal**. A preset can keep its chats to one model. Tags sort both lists.

You can export your commands and presets as a file and import others. An imported command never brings a model with it, so it cannot decide where your text goes.

## What it knows about you

Settings has a text about you and a list of things to remember, which you fill in. **Learn from your chats** is off at first. Turn it on by choosing a model: it reads what you wrote and notes lasting facts, which you can change or delete. With a model on your computer this happens once a day. With an online model it happens only when you press **Learn now**.

## Keys for services

When you add a service, **Get a key** opens its key page in your browser. Paste the key in Settings and it is kept in your desktop's keyring. Or give the name of an environment variable that holds it.

{% hint style="info" %}

New and not tested by hand yet. Documents, projects, the `/` menu and the settings for Enter and Tab are the newest part. Ollama and the online services were tried only against a stand-in.

{% endhint %}
