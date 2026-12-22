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

A snippet is text that you use often. Search for **New snippet**. Daylayer asks for a name, the text, a keyword and tags, one at a time; press **Enter** after each. For text with more than one line, copy it first and choose **Use the copied text**.

To use one, search for **Snippets**, or press **Tab** in the emoji or clipboard window until **Snippets** shows. Type part of its name, keyword, tags or text and press **Enter**. With the [GNOME extension](../get-started/gnome-extension.md) on, it is typed into the box you were typing in; otherwise it is copied. You can give **Snippets** its own keys in **Settings**, **Shortcuts**.

In the Snippets tab:

| Key or button | Does |
|---|---|
| Typing its keyword, such as `;sig` | Puts that snippet first |
| `#work` | Only snippets with the tag `work` |
| **Ctrl+Enter** | Copies instead of typing |
| **Ctrl+1** to **Ctrl+8** | Uses one of the first eight |
| **Ctrl+P**, or the star | Pins it to the top |
| The pen, the double square | Edits it in the palette, or makes a copy |
| The bin, twice | Deletes it |

Search for **Export snippets** to save them all to a file in Downloads, and **Import snippets** to read one. Import takes Daylayer's and Raycast's JSON, an Espanso match file or folder (such as `~/.config/espanso/match`), and Alfred's snippet files: unzip the `.alfredsnippets` file and give the folder. A snippet whose name you already have is skipped. Espanso's variables and forms are not imported.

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
| `{argument name="tone" default="kind" options="kind, firm"}` | The same, with a name, a default and choices; type the start of a choice |
| `{snippet name="sig"}` | Another snippet |
| `{calculator 19*3}` | The answer |
| `{cursor}` | Nothing: the cursor stays at the end, as the GNOME extension cannot move it |

Add `| uppercase`, `| lowercase`, `| trim`, `| percent-encode`, `| json-stringify` or `| json-escape` to change what goes in: `{clipboard | trim | uppercase}`.

Example:

```text
Hello {argument name="who" default="there"}, I will send it by {date offset="+3d"}.
```

{% hint style="info" %}

Snippets do not expand while you type in other apps. That would mean reading every key you press.

{% endhint %}

## Clipboard history

It is off at first. Open **Settings**, **Clipboard history** (under **Features** on the left), turn it on with the switch at the top, then turn on **Clipboard history** under **Settings** on the same page. Press **Ctrl+Alt+V** over any app, or search for **Clipboard history**. A small window opens with what you copied, newest first. Type to search, use the arrows to choose, and press **Enter**. **Tab** goes to your snippets and the emoji.

With the [GNOME extension](../get-started/gnome-extension.md) on, the window opens at your text cursor, and **Enter** types a text clip into the box you were typing in. Pictures, and apps where typing isn't possible, are copied; then paste with **Ctrl+V**.

* It keeps text, pictures and copied files. **All**, **Text**, **Links**, **Pictures**, **Colours** and **Files** at the top show one kind. Colours such as `#e8590c` or `rgb(34, 139, 230)` show a swatch. Files show their paths, and are copied back as files.
* Under each clip: when you copied it, how long it is, and the app it came from (with the GNOME extension). Pinned clips are under **Pinned**, the rest under **Recent**.
* **Ctrl+1** to **Ctrl+9** pick one of the first nine clips. **Ctrl+Enter** copies in place of typing in. In **Settings**, **Clipboard history**, **Enter in the history** can make **Enter** copy instead; then **Ctrl+Enter** types in.
* The star pins a clip (**Ctrl+P**), the bin removes it (**Delete**). The pause button stops the history until you press it again or Daylayer ends.
* **Ctrl+K** shows more for the chosen clip: copy, pin, give it a name (**Ctrl+E**, the name is searched too), edit it and then paste, save it as a snippet, delete it, delete what you copied in the last 5 minutes, hour or 24 hours, or delete all but the pinned clips. A delete there asks for **Enter** a second time.
* **Paste one after another** in **Ctrl+K** types the chosen clip, and the next time you open the history the clip you copied after it is already chosen, so **Ctrl+Alt+V**, **Enter** goes through them in the order you copied them.
* **Leave out copies from these apps** takes app names or ids, one per line, such as `KeePassXC`. It needs the GNOME extension, which says where a copy came from.
* At first it keeps 100 clips for 30 days and forgets them when Daylayer ends. Turn on **Keep it after a restart** to save it.
* Turning the history off forgets everything in it.
* Passwords that a password manager copies are left out.
* To have everything you copy, turn on the [GNOME extension](../get-started/gnome-extension.md).
