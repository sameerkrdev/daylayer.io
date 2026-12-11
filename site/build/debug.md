---
description: When a script does not show up or does not work.
icon: bug
---

# Fix a script

## It is not in the list

* Is it in `~/.local/share/daylayer/scripts`, not in a folder inside it?
* Can it run? `chmod +x` the file.
* Does its first line say what runs it, such as `#!/bin/sh` or `#!/usr/bin/env python3`?

## It is listed but fails

Press **Ctrl+K** and choose **Run in a terminal**. You see everything it prints.

Common causes:

* **A program is not found.** Daylayer may not have the `PATH` of your terminal. Use the full path, or set `PATH` in the script.
* **It waits for an answer.** A script gets no input. Use `argument1` instead.
* **It takes longer than a minute.** Start the long part in the background, or use `silent`.
* **A value with spaces breaks.** Put quotes around it: `"$1"`.

For shell scripts, [ShellCheck](https://www.shellcheck.net) finds most mistakes.
