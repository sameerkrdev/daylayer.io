---
description: Search any of 95 sites with ! and a few letters, or add your own.
icon: globe
---

# Search the web and sites

Type anything and choose **Search the web**. Or start with `??`.

Daylayer uses your default browser and that browser's search engine. Change both in **Settings**, **Command palette**.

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

Go to **Settings**, **Command palette**, **Sites to search**.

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
