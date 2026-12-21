---
description: Change selected or copied text, save snippets, keep a clipboard history.
icon: clipboard
---

# Text and clipboard

## Change some text

Select text in any app, open the palette and press **Ctrl+T**. If your desktop does not share the selection, copy the text and choose **Use the copied text**.

<figure><img src="../.gitbook/assets/palette-text.png" alt="Actions for a copied piece of JSON"><figcaption></figcaption></figure>

You can clean up spaces, change upper and lower case, sort lines, format JSON, encode Base64, find links, count words, make a QR code, show it in large letters, translate it, and more. The result goes to the clipboard. Press **Ctrl+V** to paste it.

You can also type the tool before the text: `upper hello`, `sha256 hello`.

## Snippets

A snippet is text that you use often. Search for **New snippet** and give it a name.

To use one, search for **Snippets**, or press **Tab** in the emoji or clipboard window until **Snippets** shows. Type part of its name or text and press **Enter**. With the [GNOME extension](../get-started/gnome-extension.md) on, it is typed into the box you were typing in; otherwise it is copied. You can give **Snippets** its own keys in **Settings**, **Shortcuts**.

| Placeholder | Becomes |
|---|---|
| `{date}`, `{time}` | Today's date, the time |
| `{date+3}`, `{date-1}` | The date in three days, yesterday |
| `{clipboard}` | What you copied last |
| `{uuid}` | A new UUID |
| `{argument}` | A word that Daylayer asks you for in the search field |

Example:

```text
Hello {argument}, I will send it by {date+3}.
```

{% hint style="info" %}

Snippets do not expand while you type in other apps. That would mean reading every key you press.

{% endhint %}

## Clipboard history

It is off at first. Turn on **Clipboard history** in **Settings**, **Extensions**, then turn on the history in **Settings**, **Command palette**. Press **Ctrl+Alt+V** over any app, or search for **Clipboard history**. A small window opens with what you copied, newest first. Type to search, use the arrows to choose, and press **Enter**. **Tab** goes to your snippets and the emoji.

With the [GNOME extension](../get-started/gnome-extension.md) on, the window opens at your text cursor, and **Enter** types a text clip into the box you were typing in. Pictures, and apps where typing isn't possible, are copied; then paste with **Ctrl+V**.

* It keeps text and pictures. **All**, **Text**, **Links**, **Pictures** and **Colours** at the top show one kind. Colours such as `#e8590c` or `rgb(34, 139, 230)` show a swatch.
* The star pins a clip (**Ctrl+P**), the bin removes it (**Delete**). **Clear all** at the top leaves the pinned clips. The pause button stops the history until you press it again or Daylayer ends.
* At first it keeps 100 clips for 30 days and forgets them when Daylayer ends. Turn on **Keep it after a restart** to save it.
* Turning the history off forgets everything in it.
* Passwords that a password manager copies are left out.
* To have everything you copy, turn on the [GNOME extension](../get-started/gnome-extension.md).
