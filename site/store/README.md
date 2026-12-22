---
description: Tools that other people made, and the ones you make yourself.
icon: store
---

# Extensions and the store

{% hint style="warning" %}

**The store is not open yet.** You can write an extension and load it from a folder. All of this is new and was not tested by hand.

{% endhint %}

An extension adds commands to the palette. It is a small program in any language; Daylayer draws its lists, texts and forms, so all of them look and work alike.

## Turn it on

1. Open **Extension store** in the palette.
2. Turn on the switch at the top. It is off at first.
3. If the page says that `bwrap` is missing, install it. Extensions run in its [sandbox](security.md).

## Use one

Search for the extension's command, such as `Reading list`, and press **Enter**.

| Key | What it does |
|---|---|
| **Enter** | The first action of the row |
| **Ctrl+K** | All actions |
| **Tab**, **Ctrl+Enter** | In a form: the next field, send |
| **↑**, **↓** | Goes through a list, or scrolls a text |
| **Esc** | Back |

Some extensions have a card for the empty palette. Choose it under **Settings, Cards**.

## The store

When the store opens, its page will list extensions with their author, licence, pictures and what they may do. Install, update and uninstall there. Daylayer reads the list only when you open the page, and never updates by itself. An update that wants more says so.

## How one gets into the store

1. **You build** it and open a pull request in one public repository.
2. **Machines check it**, then a person reads the code.
3. **It is packed** from exactly the code that was read, and signed.

The reasons are in [ADR 0010](https://github.com/sameerkrdev/daylayer.io/blob/main/doc/adr/0010-community-extension-store.md).
