---
description: Choose an area, draw on it, copy it.
icon: camera
---

# Screenshots

Press **Ctrl+Alt+S**. The screen freezes. Drag over an area, draw if you like, then press **Capture**. If you have not drawn anything, a double-click on the area captures it too. The picture is on your clipboard and in `Pictures/Screenshots`.

A small card then shows the picture in the corner for a few seconds. **Copy**, **Edit**, show it in its folder, or move it to the trash. Turn the card off with **Show it afterwards** in **Settings**, **Screenshot**.

With the [GNOME extension](../get-started/gnome-extension.md) the hotkey also works while a menu of the top bar is open. Over a system dialog it saves the whole screen at once. That picture is in the folder, not on your clipboard.

## Tools

Press one key to choose a tool:

| Key | Tool | Key | Tool |
|---|---|---|---|
| V | Select and move | O | Ellipse |
| P | Pen | T | Text |
| H | Highlighter | C | Callout |
| L | Line | S | Step numbers |
| A | Arrow | B | Blur |
| R | Rectangle | E | Eraser |

Change the keys in **Settings**, **Screenshot**, **Drawing tool keys**.

## Scrolling screenshots

Capture a page that is taller than the screen:

1. Select the part that scrolls.
2. Press **Scroll** under the area. Or drag the area to the bottom of the screen, hold it there for a moment and let go.
3. The first time, your desktop asks for permission. Turn on **Allow Remote Interaction** and press **Share**. Daylayer only scrolls; it never clicks or types.
4. Press **Stop** where the picture should end. It also stops at the end of the page.

The picture opens in the [image editor](image-editor.md). Press **Copy** there. It is also in `Pictures/Screenshots`.

Scrolling pauses while the mouse pointer is outside the area. To scroll yourself, press the mouse button next to **Scroll**.

{% hint style="info" %}

Moving pictures and long empty stretches can make Daylayer lose its place. Scroll back up a little until the bar shows the height again.

{% endhint %}

## Find a screenshot

Open **Screenshots and recordings** in the palette. Your captures show in a grid, newest first. Type part of a name, or:

* `date:today`, `date:yesterday`, `date:week` or `date:month`
* `name:` and a word

**Enter** copies the picture. **Ctrl+K** opens it, shows it in its folder or moves it to the trash. **Copy the newest screenshot** copies the last one without opening the list.

To see pictures and videos from other folders there too, add them in **Settings**, **Screenshot**, **Also list pictures and videos from**.

**Clean up old screenshots** moves the ones older than 7, 30, 90 or 365 days to the trash, after asking. It leaves the folders you added alone.

**Move old screenshots to the trash** in **Settings**, **Screenshot** does it by itself after 7, 30 or 90 days. It is off at first. It takes only screenshots that Daylayer saved after you turned it on and that nobody changed since. **Keep it** in **Ctrl+K** keeps one for good.

Pictures in a row: **Ctrl** and **+** or **-**, from three to six.

Searching the text inside screenshots is not there yet. The list and the filters are not tested by hand yet.

## Good to know

* **Steps** count up by themselves: 1, 2, 3, or A, B, C. Type right after you place one to add a label.
* **Frame** puts the picture on a background with rounded corners and a shadow.
* **Edit** opens the area in the [image editor](image-editor.md).
* **Ctrl+]** and **Ctrl+[** bring a mark forward or send it back.
* **Ctrl+Z** undoes.

In **Settings**, **Screenshot**, choose whether to copy or save, where to save, and whether the mouse pointer is in the picture.

{% hint style="danger" %}

To hide a password or a name, use a solid rectangle, not blur. Blurred text can sometimes be read again.

{% endhint %}
