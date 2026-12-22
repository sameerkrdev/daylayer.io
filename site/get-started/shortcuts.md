---
description: Give any command, app or script its own keys or a short name.
icon: keyboard
---

# Shortcuts and short names

## Set a shortcut

{% tabs %}

{% tab title="In the palette" %}

1. Find the command, app or script.
2. Press **Ctrl+K** and choose **Set a keyboard shortcut...**
3. Press the keys together, for example **Ctrl+Alt+E**. They are saved after a moment.

{% endtab %}

{% tab title="In Settings" %}

1. Open **Settings**, then **Shortcuts**.
2. Search for the command, app or script.
3. Click its **Keys** box and press the keys together. **Backspace** removes them.

{% endtab %}

{% endtabs %}

<figure><img src="../.gitbook/assets/settings-shortcuts.png" alt="The Shortcuts page with a short name and keys for each command"><figcaption><p>Every command in one list.</p></figcaption></figure>

The keys work at once while the palette is open. To make them work everywhere, GNOME shows a window and asks you to allow them.

With the [Daylayer GNOME extension](gnome-extension.md) on, GNOME does not ask: the keys work everywhere at once. The keys for the palette, screenshots, recording, emoji and the clipboard history are then changed in Daylayer too, on their pages in **Settings**. A red box means that GNOME or another app already uses those keys. Pick others.

{% hint style="info" %}

Two commands cannot share the same keys. Settings asks before it takes keys from another command. In the palette, the last one you set keeps them.

{% endhint %}

**Shortcuts** can show only the commands with keys, only those without, or those of one feature. When you use a command often and it has no keys, Daylayer suggests some at the top of the page. **Add** uses them, **Dismiss** does not ask again.

The keys of an app start it, bring it to the front, and hide it when it is in front already. Hiding needs the GNOME extension, and you can turn it off in **General**.

## Set a short name

A short name is a word you type in the palette, such as `sc` for **Take a screenshot**. It can have several words. Set it in the same two places.

## Two steps

With the [GNOME extension](gnome-extension.md), a shortcut can be two steps: press **Super+W**, let go, then press **T**. After the first step a small list shows what you can press next. **Esc**, a click or waiting closes it. **Wait for the second keys** on the Shortcuts page says for how long.

In Settings, click the box with the keys and press what you want:

| Press | You get |
|---|---|
| One key that types nothing, such as **F5** or a media key | That key alone |
| Keys together, such as **Super+Alt+Left** | A combination |
| A combination, and within a moment another key | Two steps. The second one may be a plain letter, a digit or an arrow |

A letter alone is refused, as you could not type it any more. Daylayer also says when another command or GNOME has the keys. Keys that are the first step of one shortcut cannot run another. This is new and was not tried by hand yet.

## Change the three main shortcuts

They belong to your desktop. Change them in **GNOME Settings**, **Apps**, **Daylayer**.
