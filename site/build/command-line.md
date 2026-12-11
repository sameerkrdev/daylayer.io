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

## Find a command's ID

Select the command in the palette, press **Ctrl+K** and choose **Copy as a command**.

Examples:

```sh
daylayer run page.emoji
daylayer run script:hello.sh
```

Pages open in the palette. If the ID does not exist, the palette opens instead.
