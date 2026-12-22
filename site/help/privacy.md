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
| `define` and a word | dictionaryapi.dev | The word |
| A translation | MyMemory (mymemory.translated.net) | The text and the two languages |
| **Ask** with Claude | Anthropic, through your own `claude` program | Your question or the selected text |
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
| Clipboard history (off at first) | Until Daylayer ends: texts in memory, pictures in `/run/user/<id>/daylayer-clipboard`. With **Keep it after a restart**: `~/.local/share/daylayer/clipboard`. Only your user can read either |
| Calendar events, while Calendar is on | In memory. An event you open in your calendar app is also in `~/.cache/daylayer/daylayer/event.ics`; only your user can read it |
| Your past searches | In memory, until Daylayer ends |
| Backups | Where you save them. A copy from before each restore, private parts included, in `~/.local/share/daylayer/backups`; only your user can read it |
| Text read in your pictures (off at first) | `~/.local/share/daylayer/picture-text.json`; only your user can read it. Turning it off deletes it |
| What you dictate | The sound is in `/run/user/<id>/daylayer-dictation` until it is written down, then deleted. The last text is in memory. With **Keep a history** (off at first): `~/.local/share/daylayer/dictations.json` |
| File names, when you search | In memory, for a few minutes |
| Screenshots, recordings, notes | Your own folders |

Two things read more, and both are off until you turn them on:

* **Put a snippet in when you type its keyword.** The GNOME extension looks at the 40 characters around your text cursor, in apps that share them, and compares them with your keywords. It keeps nothing, and leaves password boxes alone.
* **Browser history.** Daylayer reads a copy of the browsers' files when you open that page, and forgets it after.

## What it never does

* Read the keys you press, or keep what you type in other apps
* Press keys for you. With the GNOME extension it types what you just chose: an emoji, a clip, a snippet, an answer or dictated text
* Listen without the dictation pill or the recording bar on your screen
* Ask for administrator rights
