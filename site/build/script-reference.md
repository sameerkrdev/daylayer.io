---
description: Every header line and how a script runs.
icon: book
---

# Script reference

A script is a runnable file in `~/.local/share/daylayer/scripts`. Comments at its top tell Daylayer how to list it. All of them are optional.

## Header lines

Write one per line, after the comment sign of your language. `@raycast.` works in place of `@daylayer.`.

| Line | What it does | Without it |
|---|---|---|
| `@daylayer.title` | The name in the palette | The file's name |
| `@daylayer.description` | Grey text after the name | Nothing |
| `@daylayer.icon` | One emoji | A keyboard icon |
| `@daylayer.packageName` | The text on the right | "Script" |
| `@daylayer.mode` | `silent` closes the palette and shows no output. Anything else shows the output | The output is shown |
| `@daylayer.needsConfirmation` | `true` asks before it runs | It runs at once |
| `@daylayer.argument1` to `argument3` | Asks for a word before it runs. See below | It asks for nothing |

Daylayer reads the first 4,096 bytes of the file only.

## Arguments

```sh
# @daylayer.argument1 { "type": "text", "placeholder": "City" }
```

`placeholder` is the question. The answers reach your script in order: `$1`, `$2` and `$3` in a shell, `sys.argv[1]` and so on in Python.

## How it runs

| | |
|---|---|
| Folder | Your home folder |
| Output | What it prints, errors too |
| Input | None. It cannot ask questions while it runs |
| Time | It is stopped after 60 seconds, unless it is `silent` |
| Success | Exit code 0. With any other code and no output, Daylayer says "It failed." |
| Rights | Yours. A script can do anything that you can do |

## Differences from Raycast

* `compact` and `inline` modes show the full output.
* Icons that are files or addresses are not shown.
* `password` and `dropdown` arguments are asked as plain text.
* macOS tools such as `osascript` do not exist on Linux.
