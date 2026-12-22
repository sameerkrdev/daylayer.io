---
description: Every header line and how a script runs.
icon: book
---

# Script reference

A script is a runnable file in `~/.local/share/daylayer/scripts`, or in a folder you add in **Settings**, **Terminal**. Comments at its top tell Daylayer how to list it. All of them are optional.

## Header lines

Write one per line, after the comment sign of your language. `@raycast.` works in place of `@daylayer.`.

| Line | What it does | Without it |
|---|---|---|
| `@daylayer.title` | The name in the palette | The file's name |
| `@daylayer.description` | Grey text after the name | Nothing |
| `@daylayer.icon` | One emoji, or a picture file next to the script (PNG, SVG, JPEG or ICO, up to 1 MB) | A keyboard icon |
| `@daylayer.packageName` | The text on the right | "Script" |
| `@daylayer.mode` | `fullOutput` shows all output, `compact` its last line, `inline` its first line on the script's own row, `silent` nothing | All output is shown |
| `@daylayer.refreshTime` | For `inline`: how often it runs again, such as `10s`, `5m`, `1h` or `1d`. At least 10 seconds, and only while the palette is open | It runs when you press Enter |
| `@daylayer.currentDirectoryPath` | The folder it runs in. `~/` is your home folder; a path without a `/` in front starts at the script's folder | Your home folder |
| `@daylayer.needsConfirmation` | `true` asks before it runs | It runs at once |
| `@daylayer.argument1` to `argument3` | Asks for a word before it runs. See below | It asks for nothing |

Daylayer reads the first 4,096 bytes of the file only.

## Arguments

```sh
# @daylayer.argument1 { "type": "text", "placeholder": "City" }
```

For a list to choose from, use `dropdown`:

```sh
# @daylayer.argument1 { "type": "dropdown", "placeholder": "Where", "data": [{ "title": "Test server", "value": "test" }, { "title": "Live server", "value": "live" }] }
```

`placeholder` is the question. It stands beside the search text; **Tab** goes there. `"optional": true` lets it stay empty, `"percentEncoded": true` encodes it for an address, and the type `password` shows dots and is not remembered. The answers reach your script in order: `$1`, `$2` and `$3` in a shell, `sys.argv[1]` and so on in Python.

## How it runs

| | |
|---|---|
| Folder | `currentDirectoryPath`, or your home folder |
| Output | What it prints, errors too |
| Input | None. It cannot ask questions while it runs |
| Time | It is stopped after 60 seconds, unless it is `silent` |
| Success | Exit code 0. With any other code and no output, Daylayer says "It failed." |
| Rights | Yours. A script can do anything that you can do |

## Use a script for any text

A script that takes an argument can stand under every search, next to "Search the web". Choose it in the palette, press **Ctrl+K** and choose **Use for any typed text**. What you typed becomes its first argument.

## Differences from Raycast

* Icons that are addresses are not loaded.
* `password` arguments are given to the script like the others. Other programs on your computer can see them while the script runs, so do not use them for real passwords.
* macOS tools such as `osascript` do not exist on Linux.
