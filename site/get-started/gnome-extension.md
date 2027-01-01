---
description: Optional. It lets Daylayer switch windows, remember everything you copy and flash at the right time.
icon: puzzle-piece
---

# Turn on the GNOME extension

GNOME shows open windows and copied text only to its own extensions. So Daylayer brings a small one. You can ignore it: everything else works without it.

| With the extension | Without it |
|---|---|
| Switch, move and tile windows | Not possible |
| The look of the top bar, blur, the dock's corners, shell themes ([Customise](customise.md)) | Not possible |
| Places for your windows while you drag them, layouts, and sets of apps with every window in place | Not possible |
| [Desktops](../palette/desktops.md) by mouse, and [touchpad gestures](../palette/gestures.md) of your choice | Not possible |
| [Shortcuts of two steps](shortcuts.md#two-steps), such as Super+W and then T | Not possible |
| Clipboard history has everything you copy | Only what is copied while a Daylayer window is open |
| Emoji and clips open at the text cursor and are typed in | They open where the palette does and are copied |
| The notes window stays over the others | Press **Alt+Space** in it and choose **Always on Top** |
| Draw a place for a window on a grid | Not possible |
| Your next meeting in the top bar, if you turn that on | Not possible |
| The [order of the top bar's items](customise.md) | Not possible |
| [Widgets on the desktop](../palette/widgets.md), and the [monitor's](../palette/monitor.md) numbers in the top bar | Not possible |
| Your snippets go in when you type their keyword, if you turn that on | Not possible |
| The answer of a sum, or a translation, is typed into your app | It is copied |
| The screen flashes when you take the picture | It also flashes when you press the screenshot or recording keys |

{% stepper %}

{% step %}

## Log out and in once

GNOME finds new extensions only when you log in.

{% endstep %}

{% step %}

## Turn it on

Open the palette, type `switch windows`, and choose **Turn on the Daylayer extension**.

{% endstep %}

{% endstepper %}

## What it can do

It answers Daylayer and no other program. It keeps no history and does not go online. The only file it writes is one word: how GNOME's own edge snapping was set, to put it back. While you drag a window it reads where the pointer is, the right button, and Ctrl, Alt and Super; that stays inside GNOME. If you choose gestures of your own, it sees swipes with three and four fingers, and those stay there too. After the first step of a two-step shortcut it has the keyboard for a moment, while its list is on the screen; it compares the next key and forgets it. What you write on a sticky note goes to Daylayer, which saves it in your notes folder. It turns off another extension only when you press the button for it. It does not send text that your password manager marks as secret. It cannot press keys. It types only what you pick, or a snippet whose keyword you type.

{% hint style="info" %}

Tested on GNOME 50 in an automatic session, not yet in daily use.

{% endhint %}
