---
description: Open tabs, websites that rest in focus time, and pages for your AI.
icon: window
---

# Your browser

Daylayer has an extension for Chrome, Chromium, Edge, Brave, Vivaldi and Firefox. With it you can:

* search the open tabs of your browsers in the palette
* make a quick link from the page you are on
* let websites rest while you focus
* ask your AI about a page

It is off until you set it up.

{% hint style="info" %}

Added on 2026-12-22. It is not tested in a browser yet.

{% endhint %}

## Set it up

1. Open **Settings**, **Browser tabs** and turn it on.
2. Press **Connect** next to your browser. This writes one small file that lets the browser start Daylayer. **Disconnect** removes it.
3. Load the extension. It is in no browser store yet, so you load it from the folder that the page shows:

{% tabs %}

{% tab title="Chrome, Chromium, Edge, Brave, Vivaldi" %}

Open `chrome://extensions`, turn on **Developer mode**, press **Load unpacked** and choose the folder.

{% endtab %}

{% tab title="Firefox" %}

Open `about:debugging#/runtime/this-firefox`, press **Load Temporary Add-on** and choose `manifest.json` in the folder. Firefox forgets the extension when it closes, because it keeps only extensions that Mozilla has signed.

{% endtab %}

{% endtabs %}

The dot on the page in Settings then shows that a browser is connected, and **Test** asks it for an answer. After an update of Daylayer, load the extension again.

A browser from Flatpak or Snap is kept apart from the programs of your computer. It may not let the extension reach Daylayer.

## Find a tab

Search for **Open tabs** and type part of a title or address. Each row shows the site, the window and the browser.

| Press | What happens |
|---|---|
| Enter | Goes to the tab |
| Ctrl+K | Copy the address, make a quick link, ask the AI about it, close the tab |

You can give **Open tabs** [a shortcut](../get-started/shortcuts.md). Your browser's window comes to the front with the [GNOME extension](../get-started/gnome-extension.md). Without it, GNOME may only tell you that the window is ready.

**New quick link from the browser's tab** opens the form with the title and address filled in. For example: on your team's calendar page, run it, change the name to `calendar` and save. From then on, `calendar` in the palette opens the page.

## Let websites rest

1. In **Settings**, **Browser tabs**, under **Websites in focus time**, choose **These** or **All but these**.
2. Type one website per line:

    ```text
    youtube.com
    reddit.com
    ```

3. Start [focus time](time.md), such as `4x25/5 study`.

A calm page takes the place of those websites. A tab that had one open before you started stays as it is, with anything you were writing: when you go to it, the calm page opens in a tab next to it. In breaks and pauses, and when focus time is over, they are free again. They are also free when Daylayer is not running.

If you need a site for a moment, wait ten seconds on that page and press **Open it for 3 minutes**. The number of minutes is **Snooze a blocked app for** in the settings of **Focus time**. With 0 there is no such button.

A line stands for a whole website and its parts: `youtube.com` also means `m.youtube.com`. Private windows, and browsers without the extension, are not covered. To block a whole browser, use `@browsers` in the [blocked apps](time.md#blocked-apps).

## Ask the AI about a page

You need [AI answers](ai.md).

* **Ask AI about the page in the browser**: the page waits as a card. Type your question and press Enter.
* **Summarise the page in the browser**: sends the page at once. The row says to whom.
* In a chat, press **Ctrl+U** and choose **The page in the browser**.
* Or press Daylayer's button in the browser, then **Ask the AI about this page**.

If you selected text in the page, only that is taken.

For the first three, the browser wants your permission. Press Daylayer's button once, then **Let Daylayer's palette ask too**. The browser asks for access to all websites, because it cannot know which page you will ask about. You can take it away in the same place. The button works without it.

In **Settings**, **Browser tabs** you can list websites that the AI may not read, such as your bank. Daylayer then does not ask the browser for their text.

A page is text that others wrote. The AI is told to treat it as such, but it can still be misled by it. Do not trust an answer about a page more than the page.

## A dictation style by website

Turn on **Dictation style by website**. Then a line such as `mail.google.com: polite, full sentences` works among the styles in **Settings**, **Dictation**. It needs [rewriting](dictation.md) and the GNOME extension.

## What it can see

See [Privacy](../help/privacy.md#the-browser-extension).
