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
| `define` and a word | dictionaryapi.dev | The word |
| **Ask** with Claude | Anthropic, through your own `claude` program | Your question or the selected text |
| A web search or a site | Opens in your browser | What you typed |
| Install software | Your system's package sources | The package's name |

As with any website, these services can see your internet address.

## What it keeps

| What | Where |
|---|---|
| Settings | `~/.config/daylayer` |
| Snippets, links, sites, to-dos, reminders, what you use often | `~/.local/share/daylayer/palette.json`; only your user can read it |
| Clipboard history (off at first) | Until Daylayer ends: texts in memory, pictures in `/run/user/<id>/daylayer-clipboard`. With **Keep it after a restart**: `~/.local/share/daylayer/clipboard`. Only your user can read either |
| File names, when you search | In memory, for a few minutes |
| Screenshots, recordings, notes | Your own folders |

## What it never does

* Read what you type in other apps
* Press keys or paste for you
* Ask for administrator rights
