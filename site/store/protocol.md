---
description: How Daylayer and an extension talk.
icon: comments
---

# Protocol (draft)

{% hint style="warning" %}

**Draft.** Not built yet, and it will change.

{% endhint %}

An extension is a normal program. Daylayer starts it when its command is used and sends it messages. Each message is one line of JSON, on the program's input and output. So any language works, and you need no library.

Extensions do not draw anything. They say what to show, and Daylayer shows it. That keeps every extension fast, accessible and in the user's theme.

## An example

The user opens the command and types "react". Daylayer writes:

```json
{"type": "open", "command": "search"}
{"type": "query", "id": 1, "text": "react"}
```

The extension answers:

```json
{"type": "list", "for": 1, "items": [{"id": "react", "title": "react", "subtitle": "A library for user interfaces", "actions": [{"title": "Copy the install command", "copy": "npm install react"}, {"title": "Open", "open": "https://www.npmjs.com/package/react"}]}]}
```

## Pages

| Page | Shows |
|---|---|
| `list` | Rows with a title, an icon and actions |
| `detail` | Text in Markdown |
| `form` | Fields to fill in |
| `error` | What went wrong, and what to do |

## Actions

Daylayer does these itself: `copy`, `open`, `show`, `notify`. With `run`, the choice goes back to the extension.

The reasons for this design are in [ADR 0005](https://github.com/sameerkrdev/daylayer.io/blob/main/doc/adr/0005-extension-model.md).
