---
description: Show the palette or run a command from a terminal or a script.
icon: terminal
---

# Use the command line

| Command | What it does |
|---|---|
| `daylayer` | Starts Daylayer, or shows its window |
| `daylayer --background` | Starts it without a window |
| `daylayer toggle` | Shows or hides the palette |
| `daylayer run <id>` | Runs one command |
| `daylayer run <id> name=value` | Runs a command that asks for something |
| `daylayer extension new <folder>` | Makes an extension to start from. `check` and `run` help you write it. See [Write an extension](../store/start.md) |
| `daylayer mcp` | For other AI programs, which start it themselves. See [Give the AI tools](../palette/ai-tools.md) |

## Find a command's ID

Select the command in the palette, press **Ctrl+K** and choose **Copy as a command**.

Examples:

```sh
daylayer run page.emoji
daylayer run script:hello.sh
```

## Give it what it asks for

A script with arguments, a quick link with blanks, an AI command and **Start focus time for...** take values. The names are the ones you see beside the search text:

```sh
daylayer run focus.start time=50 goal="write the report"
```

Both are optional there. `time` is one of `50`, `1h 30m`, `until 16:30`, `4x25/5` or `no limit`. A name that the command does not have, a missing value or a wrong choice runs nothing, and a notification says why. Other programs on your computer can see what you type in a command line, so do not pass passwords this way.

## Good to know

Pages open in the palette. If the ID does not exist, the palette opens instead.
