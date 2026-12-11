---
description: The plan for building and sharing tools with every Daylayer user.
icon: store
---

# How the store will work

{% hint style="warning" %}

**Planned.** Nothing on the store pages works yet, and details will change. What works today is [scripts](../build/README.md). Have an opinion? [Open an issue](https://github.com/sameerkrdev/daylayer.io/issues).

{% endhint %}

Daylayer will not have every tool that you need. So anyone should be able to build one and publish it, and everyone should be able to install it from the palette.

## The idea

1. **You build** a small program in any language.
2. **You open a pull request** that adds it to one public repository.
3. **Machines check it**, then a person reads the code.
4. **It is merged and built** from exactly the code that was read.
5. **Everyone can install it** with the palette command "Extension store".

Raycast and Vicinae publish this way too. It needs no company and no server: the code, the checks and the downloads are on GitHub.

## What we promise

| | |
|---|---|
| **Open source only** | You can read every extension before you install it |
| **Permissions first** | You see what it may use before you install it |
| **No background traffic** | Daylayer reads the store's list when you open the store |
| **You decide on updates** | An update that wants more permissions says so |
| **Free** | Publishing and installing cost nothing |

## Steps

| Step | What you get |
|---|---|
| 1 | A gallery of reviewed scripts |
| 2 | Extensions with their own pages |
| 3 | The store inside the palette |
| 4 | Real limits on what an extension can touch |
| 5 | Perhaps: running Raycast extensions |

There are no dates yet. The full proposal is in [ADR 0010](https://github.com/sameerkrdev/daylayer.io/blob/main/doc/adr/0010-community-extension-store.md).
