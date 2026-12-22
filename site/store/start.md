---
description: From an empty folder to a command in the palette.
icon: seedling
---

# Write an extension

You need Python 3 or Node.js, installed by your system's package manager. Programs in your home folder, such as Node from nvm, are not found.

## Make a folder

```sh
daylayer extension new my-extension
```

This makes `my-extension` with a [manifest](manifest.md), a program and the small module `daylayer.py`. Add `node` at the end for JavaScript. The folder's name becomes the ID.

## Try it in the terminal

```sh
daylayer extension check my-extension
daylayer extension run my-extension hello Ann
```

`check` finds mistakes in the manifest and shows what users will read about permissions. `run` starts one command, prints its answer and its log.

## Use it in the palette

1. Open **Extension store** in the palette and turn it on.
2. Choose **Load a folder…** at the bottom.
3. Search for `Say hello`.

Save a file and Daylayer reads the folder again. Open the command anew to see the change.

## The program

```python
import daylayer


@daylayer.command("hello")
def hello(event):
    text = f"Hello, {event.arguments.get('who') or 'world'}!"
    return daylayer.list([
        daylayer.item(text, actions=[daylayer.copy("Copy", text)])
    ])


daylayer.start()
```

A function gets what the user did and returns a page. The modules have functions for every [page and action](protocol.md). They have no dependencies and are MIT licensed; keep the copy in your folder.

## Find a mistake

What you `print` goes to the log. Open your extension on the store page to read it. When an answer is not right, the palette names the field.

Daylayer stops a program that does not answer for 30 seconds, sends far too much, or says something that is not in the protocol.
