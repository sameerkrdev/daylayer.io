---
description: Let the AI read your notes, files or calendar, and ask before it changes anything.
icon: screwdriver-wrench
---

# Give the AI tools

At first the AI sees only what you write. With tools it can look things up and do small things for you. Turn on **Tools for the AI** in **Settings**, **AI answers**, then each tool you want.

{% hint style="warning" %}

What a tool reads goes to the AI you chat with. With a model on your computer it stays there. With an online service it does not.

{% endhint %}

## Use them

Tools work in the chat window. Ask as usual, or write **@** and a name to choose: `@notes what did I plan for the launch?`

| Name | What it can do |
|---|---|
| `@calculator` | Calculate, convert units, work out dates |
| `@clipboard` | Search what you copied |
| `@files` | Find and read text files, in folders you choose |
| `@notes` | Search, read and write notes |
| `@snippets`, `@links` | Search and save snippets; search and open quick links |
| `@calendar` | Read events and free times, add an event |
| `@reminders` | Read and set reminders |
| `@windows` | List and move windows, with the [GNOME extension](../get-started/gnome-extension.md) |
| `@system` | Dark mode, notifications, night light, volume, the media player |
| `@manual` | Search this guide |
| `@web` | Search the web with your own Brave, Tavily or SearXNG account |

Your model must support tools. If it does not, the chat says so. Claude Code answers without tools here.

## What it asks first

Tools that only read run without asking. Before it changes or sends something, a card shows the exact action. Read it, then choose **Refuse**, **Allow once** or **Always allow**.

* **Always allow** is there only for changes on your computer, never for what sends something or runs a program. It does not count in a chat that holds text from a file, a web page or a tool.
* No tool of Daylayer's own deletes anything, closes a window or runs a command.
* Hidden files, and names that look like keys or passwords, cannot be read. A password inside an ordinary note or clip can.
* Steps show under the answer, and every call is in the **Log** in Settings.

A text that the AI reads can try to mislead it. The cards are there for that, so read them.

## MCP servers

MCP servers give the AI more tools. Add a program or an address in Settings, or import a file with `mcpServers` and look at each one before you add it. A program runs with all your rights: add only what you trust. Its tools are off until you turn them on, and each call asks. If a tool changes later, it is off again.

Servers that need a sign-in in the browser do not work. Some take a token in a header instead.

## Daylayer in Claude Code and others

Turn on **Daylayer for other AI programs**, then choose what to share. In Claude Code:

```sh
claude mcp add daylayer -- daylayer mcp
```

Only tools that read can be shared. Any program you run can ask for them, without a card.

## Skills, projects and automations

* **Skills** are folders with a `SKILL.md`: instructions for a kind of task. Add the folder that holds them and turn on those you have read.
* **Projects** group chats. Their instructions and text files go along with each message.
* **Automations** ask a prompt at set times while Daylayer runs. What was missed runs once. The answer is a new chat, and a notification tells you. If another service would answer than when you saved it, it does not run.

{% hint style="info" %}

New and not tested by hand yet, nor with real models, servers or search services.

{% endhint %}
