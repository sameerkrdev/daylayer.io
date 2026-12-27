---
description: What stays on your computer, and what does not.
icon: user-shield
---

# Privacy

Daylayer has no account, no telemetry, no advertising and no servers.

## When it goes online

Only when you choose one of these:

| You choose | It contacts | It sends |
|---|---|---|
| A money conversion | The European Central Bank | Nothing about you; it downloads a list of rates |
| `weather` and a place | open-meteo.com | The place |
| The weather card, once you turn it on and name a place | open-meteo.com, when the palette opens, at most every half hour | The place |
| A weather widget on the desktop, once you name a place in its settings | open-meteo.com, every half hour while the widget is in sight | The place |
| `define` and a word | dictionaryapi.dev | The word |
| A translation | MyMemory (mymemory.translated.net), or nobody with **This computer** | The text and the two languages |
| **Translate while I type** (off at first) | MyMemory, whenever you pause in the window **Translate** | What you typed there |
| **Icons of websites** (off at first) | The websites of the quick links and bookmarks on the screen | Only the request |
| **Title and picture of links** (off at first) | The website of the link you marked | The request for that link |
| **Ask** with Claude | Anthropic, through your own `claude` program | Your question or the selected text |
| **Rewrite what I dictate**, Light or Strong (off at first) | The AI provider you chose, after each dictation; nobody outside when the model is on this computer | The dictated text, your instructions, the app's style and your list of words |
| [Tools for the AI](../palette/ai-tools.md) | The AI you chat with | What the tools you turned on read, such as notes or clips |
| An MCP server you added | That server | What you allow in the card |
| The AI's web search | Brave, Tavily or your own server, as you set it | The search, after you allow it |
| Asking the AI about [a page in your browser](../palette/browser.md) | The AI you chose | The text of that page, or what you selected in it, with its title and address |
| An automation you made | The AI you chose for it, each time it runs | Its prompt, and what its tools read |
| An extension of someone else (off at first) | What its page in Settings names. Daylayer cannot hold it to that; see [Extension security](../store/security.md) | What the extension sends |
| The [extension store](../store/README.md), once it is open | The store's address, when you open its page or install | Nothing about you; it downloads a list, pictures and packages |
| A web search or a site | Opens in your browser | What you typed |
| Report a problem | Opens the project's page on GitHub in your browser | Nothing; you write it there yourself |
| Download a speech model for dictation | huggingface.co, or openaipublic.azureedge.net for OpenAI's `whisper` | Nothing about you; it downloads one file |
| Install software | Your system's package sources | The package's name |

As with any website, these services can see your internet address.

## What it keeps

| What | Where |
|---|---|
| Settings | `~/.config/daylayer` |
| Snippets, links, sites, to-dos, reminders, what you use often | `~/.local/share/daylayer/palette.json`; only your user can read it |
| Which command you choose after a short word (at most 20 letters) | The same file, as a count per word. **Forget them** in Settings > General deletes it |
| Clipboard history (off at first) | Until Daylayer ends: texts in memory, pictures in `/run/user/<id>/daylayer-clipboard`. With **Keep it after a restart**: also in `~/.local/share/daylayer/clipboard`, encrypted, with the key in your keyring |
| Icons and pictures of websites (off at first) | `~/.cache/daylayer/daylayer/web-pictures`, not encrypted, for 30 days. **Empty** in Settings > Web deletes them |
| Which screenshots Daylayer saved, while it tidies old ones (off at first) | `~/.local/share/daylayer/daylayer/saved-pictures.json`; only your user can read it |
| Calendar events, while Calendar is on | In memory. An event you open in your calendar app is also in `~/.cache/daylayer/daylayer/event.ics`; only your user can read it |
| Your past searches | In memory, until Daylayer ends |
| Backups | Where you save them. A copy from before each restore, private parts included but without clips, in `~/.local/share/daylayer/backups`; only your user can read it |
| Text read in your pictures (off at first) | `~/.local/share/daylayer/picture-text.json`; only your user can read it. Turning it off deletes it |
| What you dictate | The sound is in `/run/user/<id>/daylayer-dictation` until it is written down, then deleted. The last text is in memory. With **Keep a history** (off at first): `~/.local/share/daylayer/dictations.json`, and a count of words and seconds in the settings |
| The AI's tools, servers, projects, automations and the log of calls | `~/.local/share/daylayer/ai`; only your user can read it. Keys and values are in your keyring |
| What an extension saves | `~/.local/share/daylayer/extension-data`. Its passwords are in your keyring |
| File names, when you search | In memory, for a few minutes |
| Screenshots, recordings, notes | Your own folders |

Two things read more, and both are off until you turn them on:

* **Put a snippet in when you type its keyword.** The GNOME extension looks at the 40 characters around your text cursor, in apps that share them, and compares them with your keywords. It keeps nothing, and leaves password boxes alone.
* **Browser history.** Daylayer reads a copy of the browsers' files when you open that page, and forgets it after.

## The browser extension

It is off until you connect a browser and load the extension. The extension talks only to Daylayer on your computer, never to a website or a server.

| Part | What Daylayer gets | When |
|---|---|---|
| Open tabs | Titles and addresses, kept in memory while they are shown | When you open **Open tabs**, make a quick link from a tab, or ask about a page |
| Pages for the AI | The title, address and text of one page | When you ask about it |
| Dictation style by website (off at first) | The titles and addresses of the tabs in front | When you start to dictate into a browser |
| Websites in focus time (off at first) | The name of a site | Only when you open it for a moment from the page that stands in for it |

* It does not run in private windows.
* It has no code that runs in your pages by itself. It reads a page only at the moments above.
* **Disconnect** in **Settings**, **Browser tabs** removes the file that lets the browser start Daylayer. Remove the extension itself in the browser.
* A page you asked about is saved with the chat, if you keep your chats.

## What it never does

* Read the keys you press, or keep what you type in other apps
* Press keys for you. With the GNOME extension it types what you just chose: an emoji, a clip, a snippet, an answer or dictated text
* Listen without the dictation pill or the recording bar on your screen
* Ask for administrator rights
