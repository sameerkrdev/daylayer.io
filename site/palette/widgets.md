---
description: Sticky notes, clocks, a calculator and more on your desktop.
icon: note-sticky
---

# Widgets on the desktop

Widgets sit on your wallpaper, below all windows. They need the [GNOME extension](../get-started/gnome-extension.md). Turn them on in **Settings → Widgets and sticky notes**.

## Add your first sticky note

1. Type `new sticky note` in the palette.
2. Go to your desktop and click the note.
3. Write. It is saved by itself.

Each note is a Markdown file in your notes folder, under `Sticky`. The arrow in the corner of the note, or **Open in Notes** in its right-click menu, opens it in the Notes window. You can also use any other editor.

While you write, the small bar under the text makes it bold, italic, underlined or struck through, adds a tick box or a list, and changes its size.

## Edit your widgets

Right-click a widget and choose **Edit widgets**, or type `edit widgets` in the palette. The widgets come above your windows, with a gallery at the bottom.

* **Add:** drag a widget out of the gallery, or click it.
* **Move:** drag it. It snaps to a light grid.
* **Resize:** right-click it and choose a size. Drag a note by any edge or corner, also without **Edit widgets**.
* **Remove:** press the cross.

| Key while editing | What it does |
|---|---|
| **Tab** | Go to the next widget |
| **Arrow keys** | Move it |
| **Shift** and arrow keys | Change its size |
| **Enter** | Its menu |
| **Delete** | Remove it |
| **Escape** | Done |

You can also move a widget without editing: drag it by the line at its top.

## What there is

| Widget | What it does |
|---|---|
| Sticky note | Six colours, three sizes of text, and [all that Markdown has](#write-in-a-sticky-note) |
| Clock, World clock | Digits or hands; the time in your cities |
| Calendar | The month and your next events |
| Calculator | With the mouse or the number keys |
| Resources | Processor, memory, temperature and network |
| Disks and uptime | Free space, and how long the computer has been on |
| Batteries | Your computer, mouse and headphones |
| Weather | For a place you type |
| Now playing | The song, with buttons |
| To-do list | The tasks of one of your notes |
| Countdown, Timer | Days until a date; a timer or stopwatch |
| Focus time | Start it and see what is left |
| Quick notes, Clipboard | Open a note, or copy a text again |
| Shortcuts | Apps and folders |
| Pictures | The pictures of a folder |
| Line of the day | Daylayer's or your own |
| Extension card | A card of an extension |

## Write in a sticky note

Click the words you want to change. The note looks the same while you write: you never see a sign of Markdown, only bold words, lists, tables and pictures. Typing the signs still works: `**bold**`, `#` for a heading, `-` for a list, `[]` for a task, `>` for a quote, ` ``` ` and Enter for code, `---` for a line. After `#`, `-`, `[]` and `>` comes a space.

Type `/` on an empty line, or click **+** at the foot, for a list of everything you can add.

| Keys | What they do |
|---|---|
| **Ctrl+B**, **Ctrl+I**, **Ctrl+U** | Bold, italic, underline |
| **Ctrl+Shift+S**, **Ctrl+Shift+H**, **Ctrl+E** | Strikethrough, highlight, code |
| **Ctrl+K** | Makes the chosen words a link; **Ctrl**+click opens one |
| **Ctrl+Shift+0** to **3** | Ordinary text, headings |
| **Ctrl+Shift+4**, **5**, **6**, **8** | Tasks, list, numbered list, code block |
| **Ctrl+Enter** | Ticks the task |
| **Tab**, **Shift+Tab** | Moves a list item in or out; in a table, the next or last cell |
| **Alt+Up**, **Alt+Down** | Moves the line |
| **Ctrl+D** | Duplicates the line |
| **Ctrl+Z**, **Ctrl+Shift+Z** | Undo, redo |
| **Ctrl+V** | Also pastes a copied picture |
| **Ctrl+N** | Another sticky note |
| **Ctrl+W**, **Esc** | Stops writing |
| **F11** | Opens the note in the Notes window |

Cities, places, folders and other texts are in **Settings → Widgets and sticky notes**.

## See them when windows are in the way

Type `show widgets above the windows`, or give that command a shortcut. Press **Escape** to go back.

The settings can also lock the widgets in place or hide them all.

{% hint style="info" %}

Only the weather widget goes online, and only after you type a place. Its name is sent to open-meteo.com.

{% endhint %}

{% hint style="warning" %}

Not tested in daily use yet. Removing a sticky note from the desktop keeps its file. Only **Move the note to the trash** takes the file away.

{% endhint %}
