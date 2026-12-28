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

A snippet is text that you use often. Turn on **Snippets** in **Settings**, then search for **New snippet**. A form opens: type the text on the left, give it a name, and press **Ctrl+Enter** to save. An icon, a keyword and tags are optional. Type `{` to list what a snippet can fill in for you, such as today's date. Those parts are coloured; red and underlined means that Daylayer does not know it.

To use one, search for **Snippets**, or type its name or keyword right in the palette. The page shows the chosen one at the side, with today's date and the rest filled in. Press **Enter**: with the [GNOME extension](../get-started/gnome-extension.md) on, it is typed into the box you were typing in; otherwise it is copied.

| Key | Does |
|---|---|
| Typing its keyword, such as `;sig` | Puts that snippet first |
| **Ctrl+P** | Only snippets with one tag |
| **Ctrl+Enter** | Copies instead of typing. **Primary action** in the settings swaps the two |
| **Ctrl+N** | A new snippet |
| **Ctrl+E**, **Ctrl+D** | Opens its form, makes a copy |
| **Ctrl+.** | Pins it to the top |
| **Ctrl+X** | Deletes it, after asking |

Search for **Export snippets** to save them all to a file in Downloads, and **Import snippets** to read one. Import takes Daylayer's and Raycast's JSON, an Espanso match file or folder (such as `~/.config/espanso/match`), Alfred's snippet files (unzip the `.alfredsnippets` file and give the folder), and a `.textexpander` or CSV file from TextExpander or aText. A snippet whose name you already have is skipped. Espanso's variables and forms are not imported, nor TextExpander's scripts. Import has not been tried with real TextExpander and aText files yet.

**Snippet library** has ready snippets for mail, notes and development. **Enter** adds one to yours, for example a meeting note with today's date. **Ctrl+K** lets you change it first.

### Placeholders

| Placeholder | Becomes |
|---|---|
| `{date}`, `{time}`, `{datetime}`, `{day}` | Today's date, the time, both, the weekday |
| `{date format="yyyy-MM-dd"}` | The date in that form |
| `{date offset="+1M -2d"}`, `{date+3}` | Another date: `y`, `M`, `w`, `d`, `h`, `m`, `s` |
| `{day locale="fr-FR"}` | In another language |
| `{clipboard}`, `{clipboard offset=1}` | What you copied last, or the one before |
| `{selection}` | The text you selected last |
| `{uuid}` | A new UUID |
| `{argument}` | A word that Daylayer asks you for in the search field |
| `{argument name="tone" default="kind" options="kind, firm"}` | The same, with a name, a default and choices, shown as a list |
| `{snippet name="sig"}` | Another snippet |
| `{calculator 19*3}` | The answer |
| `{cursor}` | Nothing: the cursor stays at the end, as the GNOME extension cannot move it |

Add `| uppercase`, `| lowercase`, `| trim`, `| percent-encode`, `| json-stringify` or `| json-escape` to change what goes in: `{clipboard | trim | uppercase}`.

Example:

```text
Hello {argument name="who" default="there"}, I will send it by {date offset="+3d"}.
```

### Some to start with

| Name | Keyword | Text |
|---|---|---|
| Signature | `;sig` | `Kind regards,` and your name on the next line |
| Follow up | `;fu` | `Hello {argument name="name"}, did you have a chance to look at this?` |
| Meeting notes | `;meet` | `Notes, {date format="EEEE d MMMM"}`, then a line each for who was there, what was decided and what comes next |
| Reply | `;re` | `{argument name="tone" options="Thanks a lot!, Thank you."} I will answer by {date offset="+2d"}.` |
| Bug report | `;bug` | `What I did:`, `What I expected:`, `What happened:`, one per line |

### Put a snippet in as you type

Type `;sig` in an app and it becomes your signature. This is off at first. Turn on **Snippet expansion** in **Settings**, **Snippets**, and turn on the [GNOME extension](../get-started/gnome-extension.md).

* **Expansion mode** says when: with the last letter of the keyword, or after a space or a punctuation mark, which then stays or is left out.
* A keyword that starts with a sign, such as `;sig`, works best: you do not type it by accident.
* If you type on very fast, the keyword stays as you typed it. Stop for a moment after it.
* **Disabled apps** are left alone.
* If the snippet asks for something, its window opens first.
* `{clipboard}` comes from the clipboard history here, so the history must be on.

The extension never sees your keys. While this is on, it looks at the 40 characters around your text cursor, which apps share with GNOME for things like autocorrect, and leaves password boxes alone. Apps that do not share them, such as most terminals and older apps, do not get snippets this way; use the Snippets page there.

{% hint style="info" %}

Tested in an automatic GNOME session with simple text boxes, not yet in daily use.

{% endhint %}

## Clipboard history

It is off at first. Turn it on in **Settings**, **Clipboard history**. Press **Ctrl+Alt+V** over any app, or search for **Clipboard history**. The palette lists what you copied by day, with the chosen clip and its details at the side: the app it came from (with the GNOME extension), its type and size, and when and how often you copied it.

With the [GNOME extension](../get-started/gnome-extension.md) on, **Enter** pastes the clip into the box you were typing in. Without it, the clip is copied; then paste with **Ctrl+V**.

| Key | Does |
|---|---|
| **Ctrl+P** | Shows one type: text, pictures, files, links, emails or colours |
| **Ctrl+Enter** | Copies in place of pasting. **Primary action** in the settings swaps the two |
| **Alt+Shift+Enter** | Pastes without bold, links and other formatting |
| **Shift+Enter** | Gathers clips: press it on each one you want, then **Enter** to paste them all |
| **Ctrl+.** | Pins a clip to the top |
| **Ctrl+E** | Edits the text, then pastes it |
| **Ctrl+Shift+E** | Gives it a name, which the search finds too |
| **Ctrl+X** | Deletes it |
| **Ctrl+Shift+X** | Deletes what you copied lately, from the last 5 minutes to the last 24 hours |
| **Ctrl+K** | All actions, such as saving it as a snippet or as a file, or pausing the history |

**Paste one after another** is a command for a hotkey. The first press pastes the newest clip, each next one the clip before it. It begins again when you copy something or wait for a minute, or with **Start pasting at the newest again**.

{% hint style="warning" %}

It adds a new line after each text. In a chat that may send the message, and in a terminal it may run the line. Turn off **New line after each text** in the settings if you use it there.

{% endhint %}

* **Update history after action** lists a clip first once you use it.
* **Disabled apps** are apps whose copies are left out, such as KeePassXC. It needs the GNOME extension, which says where a copy came from.
* **Text recognition** finds pictures by the words in them.
* At first it keeps 100 clips for 30 days, which **Keep history for** and **Clips kept** change, and forgets them when Daylayer ends. Turn on **Keep it after a restart** to save it. It is saved encrypted, and the key is in your desktop's keyring. If the keyring is locked or has no key, new copies stay in memory and **Settings**, **Clipboard history** says why. If the key is lost, nobody can read the old history; **Start a new history** puts it aside.
* Turning it off keeps the clips. **Forget everything** in its settings removes them, pinned ones too.
* Passwords that a password manager copies are left out.
* To have everything you copy, turn on the [GNOME extension](../get-started/gnome-extension.md).
