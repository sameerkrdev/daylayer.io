---
description: Search any of 95 sites with ! and a few letters, or add your own.
icon: globe
---

# Search the web and sites

Type anything and choose **Search the web**. Or start with `??`.

Daylayer uses your default browser and that browser's search engine. Change both in **Settings**, **Web**.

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

Go to **Settings**, **Web**, **Sites to search**.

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

`hello in german` in the palette translates a few words. For longer texts, search for **Translate**. A window opens with your text on the left and its translation on the right. If you selected some text first, it is there already.

* Press **Ctrl+Enter** to translate, and again to paste the translation into the app you came from. Without the [GNOME extension](../get-started/gnome-extension.md) it is copied.
* Choose the languages above each text. **Guess the language** looks at the letters and common words, on your computer.
* **Ctrl+Shift+S** swaps the languages, **Ctrl+Shift+C** copies the translation.
* **Save this pair as a command** makes, for example, **Translate English to French**. Give it its own keys in **Settings**, **Shortcuts**.

The text goes to MyMemory (mymemory.translated.net), a free service, when you press **Ctrl+Enter** and never while you type. Do not send it secrets. It takes about 5000 letters a day.

## Search the pages you visited

Turn on **Browser history** in **Settings**, **Web**. Then search for **Browser history** and type part of a title or address. It finds pages from Chrome, Chromium, Brave, Edge, Vivaldi and Firefox.

It needs the `sqlite3` program: `sudo apt install sqlite3`. Daylayer reads a copy of the browsers' files when you open the page, deletes the copy at once, and forgets the pages when you open the palette again.

Open tabs are not there yet: browsers show them only to a browser extension.

{% hint style="info" %}

The translation window and the browser history are not tested by hand yet.

{% endhint %}
