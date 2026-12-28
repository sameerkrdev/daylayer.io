---
description: Search any of 95 sites with ! and a few letters, or add your own.
icon: globe
---

# Search the web and sites

Type anything and choose **Search the web**. Or start with `??`.

Daylayer uses your default browser and that browser's search engine. Change both in **Settings**, **Web search**.

## Search one site

Type `!`, the site's letters and your words:

| Type | Searches |
|---|---|
| `!yt lofi` | YouTube |
| `!gh qt wayland` | GitHub |
| `!w linux` | Wikipedia |
| `!maps delhi` | Google Maps |
| `!so segfault` | Stack Overflow |
| `!a keyboard` | Amazon |

Type `!` alone for the whole list.

<figure><img src="../.gitbook/assets/palette-sites.png" alt="The palette lists sites with their letters, such as !yt for YouTube"><figcaption><p>A site you added comes first.</p></figcaption></figure>

## Add your own site

{% stepper %}

{% step %}

### Open the form

Go to **Settings**, **Web search**, **Sites to search**.

{% endstep %}

{% step %}

### Fill it in

Type the letters and the site's search address. Then choose how the site takes your words:

| Choice | For an address such as | Daylayer opens |
|---|---|---|
| **Parameter** | `https://example.com/search` | `https://example.com/search?q=your+words` |
| **Path** | `https://example.com/find` | `https://example.com/find/your words` |
| **No search** | `https://example.com` | Your search engine, looking only on that site |

If the words go somewhere else, put `{query}` in the address yourself.

{% endstep %}

{% step %}

### Use it

Press **Add**, then type `!` and your letters in the palette.

{% endstep %}

{% endstepper %}

{% hint style="success" %}

To find a site's search address, search for `test` on it and look at the address bar. Replace `test` with `{query}`.

{% endhint %}

## Translate

The Translator is a feature of its own: turn it on in **Settings**, **Translator**. `hello in german` in the palette translates a few words. For longer texts, search for **Translate**. A window opens with your text and its translation below. If you selected some text first, it is there already; a switch turns that off.

| Keys | What they do |
|---|---|
| Ctrl+Enter | Translate, and again to paste the translation into the app you came from. Without the [GNOME extension](../get-started/gnome-extension.md) it is copied |
| Ctrl+S | Swap the languages |
| Ctrl+P, Ctrl+Shift+P | Choose the language of your text, or of the translation |
| Ctrl+Shift+C | Copy the translation |
| Ctrl+K | All actions |
| Esc | Empty the text, then close |

**Guess the language** looks at the letters and common words, on your computer.

**Primary action** in **Settings**, **Translator** chooses between pasting and copying. The usual languages are there too, and **Create command** makes, for example, **Translate English to French**, which can have an alias and a hotkey.

The text goes to MyMemory (mymemory.translated.net), a free service, when you press **Ctrl+Enter**. Do not send it secrets. It takes about 5000 letters a day. **Translate while I type** on the same page sends it whenever you pause. It is off at first.

### Translate on your computer

Choose **This computer** under **Translate with** in **Settings**, **Translator**. Then no text goes to a website, also when a language is missing. It needs Argos Translate and a package for each pair of languages. For English to German:

```sh
pipx install argostranslate
argospm update
argospm install translate-en_de
```

The window translates while you type, and gives you the commands for a pair that is missing. If it gives no translation the first time, run `echo hello | argos-translate --from-lang en --to-lang de` in a terminal once: it may have to download a small model, and Daylayer keeps it off the network.

## Icons and pictures of websites

Two switches in **Settings**, **Web search**, both off at first:

* **Icons of websites** shows them for quick links and bookmarks.
* **Title and picture of links** shows them for the marked link in the clipboard history, and in the palette's preview (**Ctrl+Space**).

Daylayer asks the website itself and nobody else. The website then sees your internet address and the time. Links that look private, such as one to reset a password, are left alone, but Daylayer can only guess. **Empty** deletes what was fetched. With a proxy nothing is fetched.

## Search the pages you visited

Turn on **Browser history** in **Settings**, **Web search**. Then search for **Browser history** and type part of a title or address. It finds pages from Chrome, Chromium, Brave, Edge, Vivaldi and Firefox.

It needs the `sqlite3` program: `sudo apt install sqlite3`. Daylayer reads a copy of the browsers' files when you open the page, deletes the copy at once, and forgets the pages when you open the palette again.

For the tabs that are open now, use [Daylayer's browser extension](browser.md).

{% hint style="info" %}

The icons, link pictures, offline translation, translation window and the browser history are not tested by hand yet.

{% endhint %}
