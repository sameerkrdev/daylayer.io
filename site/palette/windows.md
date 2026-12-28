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
| Left, middle or right third; left, middle or right two thirds | On a third of a wide screen |
| First, second, third or last fourth; left or right three fourths | On a column of a wide screen |
| Six sixths, such as top left sixth | On a 3 × 2 grid |
| Almost maximise, centre half | Large with a margin; half the width in the middle |
| Thirds and two thirds by height | At the top, middle or bottom |
| Centre; reasonable size | In the middle, large or at 60 % |
| Centre without resizing; move to the left, right, top or bottom edge | There, at the size it has |
| Larger, smaller | A tenth of the screen more or less |
| Maximise height or width | As tall or as wide as the screen |
| Resize to a size..., move to a place... | At the pixels you type, such as `1280x720` or `100, 50` |
| Restore the size before tiling | Back where it was before Daylayer moved it |
| Maximise or restore, full screen, minimise | As it says |
| Next or previous workspace (GNOME's), next or previous screen | Somewhere else |
| Always on top, on all workspaces | Where you always see it |
| Minimise all on this screen, hide all other windows | Out of the way |

Run **Left half** again and the window becomes two thirds wide, then one third, then a half again. The same goes for the other halves. **Cycling** in the Windows settings chooses this, going on to the next screen, or nothing. The gap between windows and the one at the edges of the screen are set there too.

**Switch to the next workspace** and **Switch to the previous workspace** change the workspace you see.

On a window in **Switch windows**, **Ctrl+M** minimises, **Ctrl+Shift+W** closes, **Ctrl+F** makes it full screen and **Ctrl+H** hides its app. Ctrl+K also moves, tiles, minimises or closes that window without switching to it.

**Next window of the same app** and **Previous window of the same app** go through the windows of the app you are in. **Restart the app in front** asks first.

## Your own commands

**New command** in the Windows settings asks for a name, a size and a place, and shows it in a picture. **New window command...** in the palette takes them as text. Ctrl+K on a built-in command, **Make my own from this...**, starts from that one.

| Type | The window gets |
|---|---|
| `50% x 100% right` | Half the screen, at the right |
| `1280x720 center` | That size in pixels, in the middle |
| `* x 100%` | The full height; `*` keeps the width |
| `60%x80% top +0 +5%` | A place moved right and down by that much |
| `50%x50% left screen 2` | A place on your second screen; a name such as `HDMI-1` works too |

## Layouts

A layout is a set of places on the screen, without any apps. Turn on **Arrange windows by mouse** in **Settings, Windows**, or only the parts you want; all of it is off at first.

| Do this | What happens |
|---|---|
| Drag a window to a side, a corner or the top | It takes half or a quarter of the screen, or all of it |
| Hold **Ctrl** while dragging, or press the right mouse button too | The places of this screen's layout appear. Drop the window on one, or on the line between two for both. **Alt** as well adds places |
| Drag a window near the top edge | Small layouts come down. Drop it on a place in one |
| Drag it near another edge | A small strip shows the places that fit there |
| Right-click a title bar | Best free place, leftmost, rightmost, and small layouts to click |
| Click the layouts icon in GNOME's top bar | Choose a layout, make a new one, edit it, or tile all windows |
| Press **Super+Z** | Choose a layout with a digit or the arrows, then a place |

Afterwards the free places show your other windows as small live pictures, one place after the other. Click one to put it there. **Esc** or a click beside them stops, and so does **Esc** during a drag. A window dragged out of its place gets its earlier size back.

In **Settings, Windows, Layouts**, start from one of six and make it your own. In the editor, click a place to split it, **Ctrl+click** to split it the other way, right-click to take it away, and drag a line to move it. **Shift+click** chooses places to merge. It works from the keyboard too: **Tab**, **S**, **Shift+S**, **M**, the arrows on a line, **Ctrl+Z**, **Ctrl+S**. Each screen can have its own layout, and with **Another layout for each desktop** each desktop too. **Export** writes your layouts to a file in Downloads, and **Import…** adds those of a file.

For example: turn on the switch, drag your browser slowly to the left edge, drop it on the two thirds in the strip, then click your editor in the free third.

While Daylayer snaps windows to edges, GNOME's own edge snapping rests. It comes back when you turn Daylayer's off or quit Daylayer. If another extension, such as Tiling Assistant, also places windows, use one of the two: Settings names it and has a button that turns it off. You can turn it on again in GNOME's Extensions.

More, all off at first: neighbours that resize together, a border around the window in use in your own colour, **Super** with the arrows to go through your places (these are GNOME's keys), windows that go back when their screen returns, rules such as `Firefox: place 2, desktop 3`, and tiling all windows by themselves.

## Draw a place

Search for **Draw its place on a grid**. Drag over the cells, and the window you used last goes there. With the keyboard: the arrows move the place, **Shift** and the arrows change its size, **Enter** puts the window there and **Esc** leaves. It needs the extension.

**Set size and place** takes values, also from a terminal or script:

```sh
daylayer run window.set size=50%x100% place=right screen=2
```

Each one is optional. `size` is in percent or pixels, `place` is a side or a corner, with an offset if you like: `"top left +10 +10"`.

## Daylayer's window keys

They are set only when you turn on **Daylayer's shortcuts**, and you can change each one.

| Keys | |
|---|---|
| Super+Ctrl+arrows | Halves |
| Super+Ctrl+U, I, J, K | Quarters |
| Super+Ctrl+W, E, R, with Shift for two thirds | Thirds |
| Super+Ctrl+Enter, H, C, =, -, Backspace | Maximise, full height, centre, larger, smaller, restore |
| Super+Ctrl+Shift+arrows | The next place in that direction, also on another screen |
| Super+Ctrl+Page Up, Page Down | Another window in the same place |
| Super+Ctrl+M | Keyboard mode: a panel lists its keys |
| Super+Ctrl+T | Tile all windows, on or off |
| Super+Z, Super+Shift+Z | Choose a layout, edit this screen's layout |
| Super+Ctrl+O | Your sets of apps |

Press **Super+W**, let go, and a list shows what a second key does:

| Then | |
|---|---|
| B, [ or ] | The best free place, the leftmost, the rightmost |
| 1 to 9 | That place of the layout |
| Arrows; with Ctrl; with Shift | Go to the window there; swap with it; join the place there |
| L, Shift+L | Next or previous layout |
| Alt+1 to 9; Ctrl+1 to 9 | Go to that desktop; take the window along |
| F, N, S | Full screen, minimise, the next screen |
| O, D | The overview, the empty desktop |

**Back to the first ones** forgets the keys you gave to window commands yourself.

## Sets of apps

A set of apps opens several apps at once and puts each window in its place. **Save what's open as a set of apps...** takes the windows of the desktop you see. **New set of apps...** starts empty.

Search for its name to open it. Daylayer starts the apps that are missing, waits up to 25 seconds for their windows and puts them in place. A panel shows how each one is getting on. Some apps keep a size of their own.

**Edit** in Settings, or Ctrl+K and **Change...** in the palette, lets you choose what each window opens (a link, a file, a folder or program arguments), its GNOME desktop (GNOME leaves out a desktop that would be empty), and what happens to the other windows: they stay, are minimised, or are asked to close. **Save what's open into it** saves it again, separately for each set of screens.

**Offer my windows after login** saves which apps are open and where, on this computer only. After the next login a notification offers to open them again. What was open inside them is up to each app.

## Keys of another window manager

**Window keys of another app** shows Daylayer's keys and the default keys of Rectangle and Magnet, Spectacle or Windows. Nothing is set until you choose **Use these keys** and confirm. Keys that another Daylayer command has are left out. GNOME uses some of the Windows keys itself. **Take these keys away again** removes them.

Give the ones you use most [a shortcut](../get-started/shortcuts.md).

{% hint style="info" %}

The commands added on 2026-12-22 need the extension as installed with them. GNOME loads it only after you log out and in once. They are not tested by hand yet.

{% endhint %}
