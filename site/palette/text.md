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

A snippet is text that you use often. Search for **New snippet**. A form opens: give it a name, type the text on as many lines as you need, and press **Ctrl+Enter** to save. A keyword and tags are optional. **Insert** lists what a snippet can fill in for you, such as today's date. Those parts are coloured; red and underlined means that Daylayer does not know it.

To use one, search for **Snippets**, or press **Tab** in the emoji or clipboard window until **Snippets** shows. Type part of its name, keyword, tags or text and press **Enter**. With the [GNOME extension](../get-started/gnome-extension.md) on, it is typed into the box you were typing in; otherwise it is copied. You can give **Snippets** its own keys in **Settings**, **Shortcuts**.

In the Snippets tab:

| Key or button | Does |
|---|---|
| Typing its keyword, such as `;sig` | Puts that snippet first |
| `#work` | Only snippets with the tag `work` |
| **Ctrl+Enter** | Copies instead of typing. **Enter on a snippet** in **Settings**, **Everyday tools** swaps the two |
| **Ctrl+1** to **Ctrl+8** | Uses one of the first eight |
| **Ctrl+P**, or the star | Pins it to the top |
| The pen, the double square | Opens its form, or makes a copy |
| The bin, twice | Deletes it |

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

Type `;sig` in an app and it becomes your signature. This is off at first. Turn it on in **Settings**, **Everyday tools**, **Put a snippet in when you type its keyword**, and turn on the [GNOME extension](../get-started/gnome-extension.md).

* **At once** puts it in with the last letter of the keyword. **After a space** waits for a space or a punctuation mark, and keeps it.
* A keyword that starts with a sign, such as `;sig`, works best: you do not type it by accident.
* If you type on very fast, the keyword stays as you typed it. Stop for a moment after it.
* **Not in these apps** takes app names or ids, one per line.
* If the snippet asks for something, its window opens first.
* `{clipboard}` comes from the clipboard history here, so the history must be on.

The extension never sees your keys. While this is on, it looks at the 40 characters around your text cursor, which apps share with GNOME for things like autocorrect, and leaves password boxes alone. Apps that do not share them, such as most terminals and older apps, do not get snippets this way; use the Snippets window there.

{% hint style="info" %}

Tested in an automatic GNOME session with simple text boxes, not yet in daily use.

{% endhint %}

## Clipboard history

It is off at first. Open **Settings**, **Clipboard history** (under **Features** on the left), turn it on with the switch at the top, then turn on **Clipboard history** under **Settings** on the same page. Press **Ctrl+Alt+V** over any app, or search for **Clipboard history**. A small window opens with what you copied, newest first. Type to search, use the arrows to choose, and press **Enter**. **Tab** goes to your snippets and the emoji.

With the [GNOME extension](../get-started/gnome-extension.md) on, the window opens at your text cursor, and **Enter** types a text clip, as plain text, into the box you were typing in. Pictures, and apps where typing isn't possible, are copied; then paste with **Ctrl+V**.

* It keeps text, pictures and copied files. **All**, **Text**, **Links**, **Pictures**, **Colours** and **Files** at the top show one kind; emails are under **Links**. A link shows the title of its page when it is one of your bookmarks and **Bookmarks** is on in **Settings**, **Web**. Colours such as `#e8590c` or `rgb(34, 139, 230)` show a swatch. Files show their paths, and are copied back as files.
* Under each clip: when you copied it, how long it is, and the app it came from (with the GNOME extension). Pinned clips are under **Pinned**, the rest under **Recent**.
* **Ctrl+1** to **Ctrl+9** pick one of the first nine clips. **Ctrl+Enter** copies in place of typing in. In **Settings**, **Clipboard history**, **Enter in the history** can make **Enter** copy instead; then **Ctrl+Enter** types in.
* The star pins a clip (**Ctrl+P**), the bin removes it (**Delete**). The pause button stops the history until you press it again or Daylayer ends.
* **Ctrl+K** shows more for the chosen clip: copy, pin, give it a name (**Ctrl+E**, the name is searched too), edit it and then paste, save it as a snippet, delete it, delete what you copied in the last 5 minutes, hour or 24 hours, or delete all but the pinned clips. A delete there asks for **Enter** a second time.
* **Ctrl+Enter** copies a text with the formatting it had, bold and links included. **Ctrl+K** has **Copy as plain text**, and **Copy its HTML** when it had some.
* **Shift+Enter** gathers clips: press it on each one you want, then **Enter** to paste them all, one per line. **Esc** lets them go.
* **Paste one after another** in **Ctrl+K** types the chosen clip, and the next time you open the history the clip you copied after it is already chosen, so **Ctrl+Alt+V**, **Enter** goes through them in the order you copied them.
* **Move a used clip to the top** in the settings lists a clip first once you use it.
* **Leave out copies from these apps** takes app names or ids, one per line, such as `KeePassXC`. It needs the GNOME extension, which says where a copy came from.
* At first it keeps 100 clips for 30 days and forgets them when Daylayer ends. Turn on **Keep it after a restart** to save it. It is saved encrypted, and the key is in your desktop's keyring. If the keyring is locked or has no key, new copies stay in memory and **Settings**, **Clipboard history** says why. If the key is lost, nobody can read the old history; **Start a new history** puts it aside.
* Turning the history off forgets everything in it.
* Passwords that a password manager copies are left out.
* To have everything you copy, turn on the [GNOME extension](../get-started/gnome-extension.md).
