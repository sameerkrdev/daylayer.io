---
description: Switch between windows and put them where you want.
icon: window-restore
---

# Windows

{% hint style="warning" %}

This needs the [GNOME extension](../get-started/gnome-extension.md).

{% endhint %}

## Switch

Type a window's title, or open **Switch windows**.

## Move and tile

Type `window` for the list. The command works on the window that you used last.

| Command | Puts the window |
|---|---|
| Left, right, top or bottom half | On half of the screen |
| Four quarters | In a corner |
| Left, middle or right third; left or right two thirds | On a third of a wide screen |
| First, second, third or last fourth; left or right three fourths | On a column of a wide screen |
| Six sixths, such as top left sixth | On a 3 × 2 grid |
| Centre; reasonable size | In the middle, large or at 60 % |
| Centre without resizing; move to the left, right, top or bottom edge | There, at the size it has |
| Maximise height or width | As tall or as wide as the screen |
| Resize to a size..., move to a place... | At the pixels you type, such as `1280x720` or `100, 50` |
| Restore the size before tiling | Back where it was before Daylayer moved it |
| Maximise or restore, full screen, minimise | As it says |
| Next or previous workspace, next or previous screen | Somewhere else |
| Always on top, on all workspaces | Where you always see it |
| Minimise all on this screen, hide all other windows | Out of the way |

Run **Left half** again and the window becomes two thirds wide, then one third, then a half again. The same goes for the other halves. Turn this off, or set a gap around and between windows, in the Windows settings.

**Switch to the next workspace** and **Switch to the previous workspace** change the workspace you see.

On a window in **Switch windows**, Ctrl+K moves, tiles, minimises or closes that window without switching to it.

**Next window of the same app** and **Previous window of the same app** go through the windows of the app you are in. **Restart the app in front** asks first.

## Your own commands

**New window command...** asks for a name and a place. Ctrl+K on a built-in command, **Make my own from this...**, starts from that one.

| Type | The window gets |
|---|---|
| `50% x 100% right` | Half the screen, at the right |
| `1280x720 center` | That size in pixels, in the middle |
| `* x 100%` | The full height; `*` keeps the width |
| `60%x80% top +0 +5%` | A place moved right and down by that much |
| `50%x50% left screen 2` | A place on your second screen; a name such as `HDMI-1` works too |

## Layouts

A layout is a set of apps with a place for each window. **Save the windows on screen as a layout...** takes the windows of the workspace you see. **New window layout...** starts empty.

Search for the layout's name to run it. Daylayer starts the apps that are missing, waits up to 25 seconds for their windows and puts them in place. It tells you which did not open. Some apps keep a size of their own.

Ctrl+K on a layout, **Change...**, lets you change each window's place, choose what it opens (a link, a file, a folder or program arguments), add apps, and choose what happens to the other windows: they stay, are minimised, or are asked to close.

## Keys of another window manager

**Window keys of another app** shows the default keys of Rectangle and Magnet, Spectacle or Windows. Nothing is set until you choose **Use these keys** and confirm. Keys that another Daylayer command has are left out. GNOME uses some of the Windows keys itself. **Take these keys away again** removes them.

Give the ones you use most [a shortcut](../get-started/shortcuts.md).

{% hint style="info" %}

The commands added on 2026-12-22 need the extension as installed with them. GNOME loads it only after you log out and in once. They are not tested by hand yet.

{% endhint %}
