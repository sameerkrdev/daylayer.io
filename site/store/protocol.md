---
description: How Daylayer and an extension talk.
icon: comments
---

# Protocol

This is version 1. An extension is a normal program. Daylayer writes messages to its input and reads answers from its output, one JSON object a line. The modules for Python and Node do this for you.

## An example

Daylayer writes:

```json
{"type": "open", "id": 1, "protocol": 1, "command": "search", "arguments": {}, "preferences": {}, "language": "en-GB", "theme": "dark"}
```

The extension answers and names the message in `for`:

```json
{"type": "list", "for": 1, "items": [{"id": "react", "title": "react", "actions": [{"title": "Copy the install command", "copy": "npm install react"}]}]}
```

## What Daylayer sends

| Type | When | Fields besides `id` |
|---|---|---|
| `open` | The user opens a command | `protocol`, `command`, `arguments`, `preferences`, `language`, `theme` |
| `card` | The palette opens and its card is there | The same |
| `query` | The user types on a list with `asks` | `page`, `text` |
| `action` | The user chooses an action with `run` | `page`, `action`, `item` |
| `submit` | The user sends a form | `page`, `values` |
| `quit` | It is not needed any more. End within two seconds | None, and no `id` |

Ignore a type that you do not know.

## What an extension sends

| Type | Fields | Needs `for` |
|---|---|---|
| `list`, `detail`, `form` | A [page](#pages) | Yes |
| `card` | `title`, `subtitle`, `icon` | Yes |
| `error` | `text`: what went wrong, and what to do | Yes |
| `close` | `text`, shown as a notification. Closes the palette | Yes |
| `toast` | `text`, a line below the page | No |
| `notify` | `title`, `text`. Needs the permission; one in ten seconds | No |

Answer every message once. When the user has asked something newer, Daylayer drops the older answer.

## Pages

Every page can have a `title` and a `page`, its name. The same name replaces the page that shows. Another name puts the new page on top, and **Esc** goes back.

| Page | Fields |
|---|---|
| `list` | `items`, or `sections` with a `title` and `items`; `placeholder`; `empty`, shown when there are no rows; `grid` for icons in columns; `asks` to get what is typed |
| `detail` | `markdown`; `facts`, a list of `label` and `value`; `actions` |
| `form` | `fields`, as in the [manifest](manifest.md#fields); `submit`, the text of the button; `problems`, from a field's name to what is wrong |

A row has a `title`, and if you like `id`, `subtitle`, `icon`, `keywords`, `accessories` (up to three short texts on the right), `preview` (plain text for **Ctrl+Space**) and `actions`.

Markdown shows no pictures and no HTML. Links open when the user clicks them and the manifest allows the site.

## Actions

The first one runs on **Enter**, the others are under **Ctrl+K**. An action has a `title` and exactly one of these:

| Field | What happens |
|---|---|
| `copy` | Daylayer copies the text |
| `open` | Daylayer opens the web address |
| `run` | Your program gets an `action` message with this name |

It can also have an `icon`, `keys` such as `Ctrl+Shift+E`, and `confirm`, which asks the user once more.

## Icons

An `icon` is a colour such as `#356ac3`, an emoji, or one of Daylayer's names: `star`, `bell`, `link`, `code`, `note`, `folder`, `image`, `calendar`, `timer`, `check`, `plus`, `trash`, `search`, `info` and others.

## Limits

| What | Most |
|---|---|
| One line | 1 MB, 12 levels deep |
| Rows, sections, actions in a row | 500, 50, 20 |
| Titles and other short texts | 200 characters are shown, 2,000 are allowed |
| Markdown, text to copy | 100,000 characters |
| Messages | 200, or 16 MB, in ten seconds |
| Time for an answer | 30 seconds |

Anything else is a mistake: Daylayer stops the program and says which field is wrong.

The reasons for this design are in [ADR 0033](https://github.com/sameerkrdev/daylayer.io/blob/main/doc/adr/0033-extension-protocol.md).
