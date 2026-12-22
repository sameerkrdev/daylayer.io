---
description: Common problems and what to do.
icon: screwdriver-wrench
---

# Troubleshooting

<details>

<summary>The shortcut does nothing</summary>

1. Is Daylayer running? Open it from your apps.
2. Look in **GNOME Settings**, **Apps**, **Daylayer** for its shortcuts. You may have refused them once.
3. Or set your own: in **GNOME Settings**, **Keyboard**, **Custom Shortcuts**, add one with the command `daylayer toggle`.

</details>

<details>

<summary>A shortcut that I set works only while the palette is open</summary>

GNOME has to allow it. Look in **GNOME Settings**, **Apps**, **Daylayer**.

</details>

<details>

<summary>Clipboard history is almost empty</summary>

Without the [GNOME extension](../get-started/gnome-extension.md), Daylayer sees only what is copied while one of its windows is open.

</details>

<details>

<summary>"Switch windows" says that it needs an extension</summary>

Log out and in once, then choose **Turn on the Daylayer extension** there.

</details>

<details>

<summary>Screen recording does not start</summary>

Start Daylayer in a terminal to see what it says: quit it first, then run `daylayer`. On NVIDIA cards, try **Settings**, **Screen recording**, **Encoder**, **Processor only**.

</details>

<details>

<summary>The first file search is slow</summary>

Daylayer reads your file names the first time. Later searches are fast. After a few minutes without one it forgets them to save memory.

</details>

<details>

<summary>"The history is not saved as it should be"</summary>

The clipboard history is saved encrypted, and its key is in your desktop's keyring. Unlock the keyring, then press **Try again** in **Settings**, **Clipboard history**. If the key is gone, the old history cannot be read any more. **Start a new history** moves it to a folder beside the new one and deletes nothing.

</details>

## Still stuck?

[Open an issue](https://github.com/sameerkrdev/daylayer.io/issues/new/choose). Paste the text of **Settings**, **Diagnostics**. Do not post private screenshots or passwords.
