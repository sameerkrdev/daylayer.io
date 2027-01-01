---
description: Change how your desktop looks, and put it back whenever you want.
icon: palette
---

# Customise the desktop

{% hint style="warning" %}

This is new and not tested by hand yet. It is for GNOME.

{% endhint %}

Turn on **Customise the desktop** in Daylayer's settings. Then press **Open** there, or type `customise` in the palette.

The top of the window shows a drawing of your desktop. Changes take effect at once.

| Keys | What they do |
|---|---|
| Ctrl+Z | Take the last change back |
| Escape or Ctrl+W | Close the window |

## Looks

A look changes everything with one press. There are six: Morning, Midnight, Orchard (like macOS), Taskbar (like Windows), Compact and Clear (high contrast).

**Save this look** keeps the desktop as it is now. **Export** saves it as a file in Downloads, without wallpaper from your home folder. **Import** adds someone's file to the list. It cannot start anything, and it is used only when you press it.

**Put everything back** sets each setting to what it was before Daylayer first changed it.

## Example: a desktop like macOS

1. Press **Orchard** in Looks.
2. In **Dock**, drag **Icon size** to 56.
3. In **Wallpaper**, choose a picture.
4. In **Colours**, press **Suggest**, then **Use it**.
5. In **Looks**, type `My Mac` and press **Save**.

## What is on the pages

| Page | What you can change |
|---|---|
| Colours | Light, dark, by the clock or with the sun; accent colour; high contrast; Night Light |
| Wallpaper | A picture for light and dark mode, how it fits, a slideshow of a folder, gradients and plain colours |
| Dock | Side, size, shape, hiding, opacity, corners, blur, growing icons, what is in it |
| Top bar | Opacity, blur, floating, height, hiding, the clock, and the order of everything in it |
| Blur | Where, how strong, and off on battery |
| Themes and icons | Icons, pointer, older apps, the shell and sounds |
| Fonts | Which, how large and how they are drawn |
| Windows and desktop | Title bar buttons, double click, focus, animation speed, desktop icons, sounds |

To move something in the top bar, open **Top bar** and go to **Order of the items**. Drag an item to another place in **Left**, **Middle** or **Right**, or go to it with Tab and use the arrow keys. This works for GNOME's items, Daylayer's and those of other extensions. **Put back** returns everything to where it was.

## Good to know

- The top bar, blur, the dock's corners and growing icons, shell themes and animation speed need the [GNOME extension](gnome-extension.md). They last while Daylayer runs.
- The dock page works with Ubuntu Dock and Dash to Dock. GNOME alone has no dock on the desktop.
- Newer GNOME apps, such as Files, ignore themes for apps. They follow the mode and the accent colour.
- To add a theme, unpack it into `~/.local/share/themes`, `~/.local/share/icons` or `~/.local/share/sounds`.
- Blur costs power. It rests on battery unless you change that.
- Extensions such as Blur my Shell or Just Perfection change the same things. Settings, Customise lists those that are on, with a button to turn each off.
- The lock screen shows your wallpaper, blurred. GNOME has no setting for another picture there.
- Sets of apps and tiling are on the page [Windows](../palette/windows.md).
