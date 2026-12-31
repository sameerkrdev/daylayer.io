---
description: Give any command, app or script its own hotkey or alias.
icon: keyboard
---

# Hotkeys and aliases

A hotkey runs a command from anywhere. An alias is a short word that finds it in the palette, such as `ss` for **Take a screenshot**.

## Set them

{% tabs %}

{% tab title="In the palette" %}

1. Find the command, app or script.
2. Press **Ctrl+K**, choose **Configure...**, then **Set a hotkey...** or **Set an alias...**
3. Press the keys together, for example **Ctrl+Alt+E**, or type the alias and press **Enter**. An empty alias takes it away.

{% endtab %}

{% tab title="In Settings" %}

1. Open **Settings**, then **Shortcuts**, and open the group of the feature. The page of each feature has the same list under **Commands**.
2. Click **Add alias** or **Record hotkey** in the row of the command. **Backspace** removes a hotkey.
3. The box at the end of the row takes the command out of the palette, and brings it back.

{% endtab %}

{% endtabs %}

With the GNOME extension on, a key that you change on Daylayer's page in GNOME Settings changes here too. The other way round, GNOME Settings keeps showing the old one.

<figure><img src="../.gitbook/assets/settings-shortcuts.png" alt="The Shortcuts page with the commands grouped by feature"><figcaption><p>Open a feature to give its commands an alias or a hotkey.</p></figcaption></figure>

The keys work at once while the palette is open. To make them work everywhere, GNOME shows a window and asks you to allow them.

With the [Daylayer GNOME extension](gnome-extension.md) on, GNOME does not ask: the keys work everywhere at once. The keys for the palette, screenshots, recording, emoji and the clipboard history are then changed in Daylayer too, on their pages in **Settings**. A red box means that GNOME or another app already uses those keys. Pick others.

{% hint style="info" %}

Two commands cannot share the same keys. Settings asks before it takes keys from another command. In the palette, the last one you set keeps them.

{% endhint %}

The list at the top right of **Shortcuts** shows only the commands with a hotkey, with an alias, or those that are on or off. When you use a command often and it has no keys, Daylayer suggests some at the top of the page. **Add** uses them, **Dismiss** does not ask again.

The keys of an app start it, bring it to the front, and hide it when it is in front already. Hiding needs the GNOME extension, and you can turn it off on the **Apps** page.

## Ready-made aliases

These work until you choose others, or give the same letters to something else:

| Alias | Command |
|---|---|
| `cb` | Clipboard history |
| `ss` | Take a screenshot |
| `sr` | Record the screen |
| `cp` | Pick a colour |
| `fs` | Search files |
| `ft` | Focus time |
| `ql` | Quick links |
| `ps` | Running programs |
| `nn` | New page in Notes |
| `ks` | Shortcuts |

An alias can have several words.

## Two steps

With the [GNOME extension](gnome-extension.md), a shortcut can be two steps: press **Super+W**, let go, then press **T**. After the first step a small list shows what you can press next. **Esc**, a click or waiting closes it. **Wait for the second keys** on the Keyboard page says for how long.

In Settings, click the box with the keys and press what you want:

| Press | You get |
|---|---|
| One key that types nothing, such as **F5** or a media key | That key alone |
| Keys together, such as **Super+Alt+Left** | A combination |
| A combination, and within a moment another key | Two steps. The second one may be a plain letter, a digit or an arrow |

A letter alone is refused, as you could not type it any more. Daylayer also says when another command or GNOME has the keys. Keys that are the first step of one shortcut cannot run another. This is new and was not tried by hand yet.

## Change the three main shortcuts

They belong to your desktop. Change them in **GNOME Settings**, **Apps**, **Daylayer**.
