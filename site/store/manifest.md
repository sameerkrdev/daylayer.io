---
description: The file that describes an extension.
icon: file-lines
---

# Manifest

Every extension has a `daylayer.json` in its folder. Daylayer reads the commands from it, so the program starts only when it is used.

{% code title="daylayer.json" %}

```json
{
  "id": "npm-search",
  "name": "npm Search",
  "description": "Search npm packages and copy the command that installs one.",
  "version": "1.0.0",
  "protocol": 1,
  "author": "Your name",
  "license": "MIT",
  "owners": ["your-github-name"],
  "run": ["python3", "src/main.py"],
  "commands": [
    {
      "id": "search",
      "title": "Search npm packages",
      "keywords": ["node", "javascript"]
    }
  ],
  "permissions": {
    "hosts": ["registry.npmjs.org"],
    "links": ["www.npmjs.com"],
    "clipboard": true
  }
}
```

{% endcode %}

A field that is not listed here is a mistake, and so is one of the wrong type.

| Field | Meaning |
|---|---|
| `id` | Small letters, digits and hyphens, at most 40. Never changes |
| `name` | At most 40 characters |
| `description` | One sentence, at most 200 characters |
| `version` | Three numbers: `1.2.3` |
| `protocol` | `1`, the version of the [protocol](protocol.md) |
| `author`, `license` | Your name, and an SPDX name such as `MIT` |
| `owners` | GitHub names that approve changes. Only the store needs it |
| `run` | The program and its arguments, at most 10. A name such as `python3`, or a file in the folder. Never a shell line |
| `commands` | 1 to 20 |
| `preferences` | Fields that the user fills in once, at most 20 |
| `permissions` | Everything that it uses outside itself |

## Commands

| Field | Meaning |
|---|---|
| `id`, `title` | Needed. The palette lists the title |
| `description`, `icon`, `keywords` | Optional. For icons see the [protocol](protocol.md#icons) |
| `arguments` | At most 3 fields to type beside the search: `text`, `password` or `choice` |
| `card` | `true` if it can fill a card |

## Fields

Arguments, preferences and [forms](protocol.md#pages) use the same fields.

| Field | Meaning |
|---|---|
| `name`, `title` | For your program, and for the user |
| `description` | A line of help |
| `type` | `text` (when missing), `lines`, `password`, `choice` or `switch` |
| `choices` | For `choice`: `[{"title": "Large", "value": "l"}]` |
| `value` | What is in it at first. Not for a password. `true` for a switch |
| `required` | `true` if it must be filled in |

Your program gets every value as a text. A switch that is on is `"true"`, one that is off is empty. Passwords are kept in the user's keyring.

## Permissions

| Field | Meaning | Held by |
|---|---|---|
| `hosts` | Names it connects to. Without any it has no network | Partly: with one host it can reach all |
| `links` | Sites that it may open in the browser: `example.org`, `*.example.org`, or `*` for all | Daylayer |
| `folders` | `[{"path": "~/Notes", "write": true}]`. Not the home folder, not hidden ones | The sandbox |
| `programs` | Programs that it starts | The review only |
| `clipboard` | It may copy, when the user chooses that | Daylayer |
| `notifications` | It may show notifications | Daylayer |

What this protects from, and what not, is in [Extension security](security.md).
