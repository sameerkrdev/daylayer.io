---
description: Pages, to-do lists, code and any text file, in tabs. All of it stays ordinary files.
icon: note-sticky
---

# Notes

Notes is an extension. Turn it on in the settings, under **Notes**. There you can also give **Show or hide notes** its own keys and choose the folder.

| In the palette | What happens |
|---|---|
| **Show or hide notes** | Opens the window with your tabs as you left them |
| **New note** | An empty page |
| **Today's note** | One page for each day |
| **Search notes** | Finds words in titles and texts |
| **Recently deleted notes** | Those in the trash; Enter puts one back |
| **Add to a note** | Puts the selected or copied text at the end of a page |

The window has two sizes, and **F11** changes it. The full one has all pages at its side. The small one stays over your other windows if you have the [GNOME extension](../get-started/gnome-extension.md). Without it, press **Alt+Space** in the window and choose **Always on Top**.

Pictures, videos and video projects that a page links to show as cards at the foot of the window. A click opens one in its tool. **Use in…** at the top right hands the page, or the words you selected, to the video editor as a title, to the translator, a sticky note or a reminder. If the text has a time in it, such as “Saturday at eight”, the reminder is filled in with it.

## Two examples

**Plan a trip.** Press **Ctrl+N** and type `# Lisbon`, then Enter. Type `/`, choose **Page inside this one**, and call it Packing. Type `[]`, a space and what to take; Enter gives the next box. A click ticks it off. Packing is now inside Lisbon in the list, and the two move together.

**Fix a settings file.** Press **Ctrl+O** and choose the file, such as `config.json`. The foot of the window says if something is wrong in it and in which line; click that to go there. **Ctrl+S** saves. Until you save, the file stays as it was, and your changes are there again after a restart.

## Types of pages

**Ctrl+N** makes an ordinary page. **Ctrl+Shift+N** lists the others.

| Type | What it does |
|---|---|
| **Page** | Text with headings, lists, boxes, tables and pictures. Markdown's signs show only where you type |
| **To-do list** | Boxes to tick, how many are done, and only the open or done ones if you like. Write `@2026-12-24` for a due date |
| **Markdown** | Every sign shows. **Ctrl+Shift+M** shows how it will look |
| **Plain text** | No styles |
| **Code** | Colours, line numbers and matching brackets |
| **JSON** | Finds the first mistake. **Ctrl+K** writes one value a line, takes the spaces out or sorts the names |
| **Templates** | Meeting, journal, project and week. Pages you put in a folder named `Templates` are listed too |

Click the type at the foot of the window to turn a page into another one.

## Write

Type `/` at the start of a word for headings, lists, boxes, tables, pictures, dates and reminders. Or type Markdown at the start of a line, with a space after it: `#` for a heading, `-` for a list, `[]` for a task.

| Keys | What they do |
|---|---|
| **Ctrl+B**, **Ctrl+I**, **Ctrl+U** | Bold, italic, underline |
| **Ctrl+Shift+X**, **Ctrl+Shift+H** | Strikethrough, highlight |
| **Ctrl+E**, **Ctrl+Alt+C** | Code in the line, code block |
| **Ctrl+K** on chosen words, or **Ctrl+L** | Link; **Ctrl**+click opens one |
| **Ctrl+Shift+0** | Plain text again |
| **Ctrl+Shift+1** to **3** | Headings |
| **Ctrl+Shift+4**, **5**, **6** | Task list, list, numbered list |
| **Ctrl+Shift+8** | Code block |
| **Ctrl+Alt+Q** | Quote |
| **Ctrl+Enter** | Ticks a task |
| **Tab**, **Shift+Tab** | Moves a list item in or out; in a table, the next or last cell |
| **Alt+Up**, **Alt+Down** | Moves the line |
| **Ctrl+D** | Duplicates the block you are in |
| **Ctrl+/**, **Ctrl+Shift+K** | What can be done with the block you are in |
| **Ctrl+.** | Folds what is under a heading or list item |
| **Ctrl+Shift+O** | Table of contents |
| **Ctrl+/** in a code file | Makes the lines a comment |
| **F5** | Time and date |

The keys are those of Notion where Notion has one. **Ctrl+Alt** with a number works as well: **0** to **3** for text and headings, **7** to **9** for lists.

The signs of Markdown, such as the stars around bold words, are hidden. One shows when the cursor is right beside it, so that you can take it away. **Backspace** at the start of a heading, list or quote makes it ordinary text.

A table has lines and a head. **Tab** goes to the next cell, **Enter** makes a row, and the buttons below it add and delete rows and columns. A table that is wider than the page shows as it is written.

Type `:` and two letters, such as `:ro`, for emoji. Type `[[` for a link to another page; **Ctrl**+click makes the page if there is none. The foot of a page lists the pages that link to it.

The dots left of a block move it when you drag them, and open its menu when you click. The **+** beside them adds a block below.

Paste a copied picture, or drop picture files on the page. A pasted one is saved in the folder `pictures` beside your notes. Pictures from the web are not fetched.

## Find your way

| Keys | What they do |
|---|---|
| **Ctrl+P** | All pages: type to search, **F2** renames, **Delete** moves one to the trash |
| **Ctrl+N** or **Ctrl+T**, **Ctrl+Shift+D** | New page, today's page |
| **Ctrl+Shift+P** | Pins the page |
| **Ctrl+1** to **Ctrl+9** | Opens a pinned page |
| **Ctrl+[**, **Ctrl+]** | Back and forward |
| **Ctrl+Tab**, **Ctrl+Shift+Tab** | Next tab, tab before |
| **Ctrl+W**, **Ctrl+Shift+T** | Closes the tab, opens it again |
| **Ctrl+F**, **Ctrl+H** | Find, find and replace |
| **F3**, **Shift+F3** | Next find, find before |
| **Ctrl+G** | Goes to a line |
| **Ctrl+O**, **Ctrl+S**, **Ctrl+Shift+S** | Opens a file, saves, saves as |
| **Ctrl++**, **Ctrl+-**, **Ctrl+0** | Larger, smaller, normal text |
| **F11** | Full or small window |
| **Ctrl+K** | Every action, also copy or save as Markdown, HTML or plain text |

In the list of pages, drag a page onto another to put it inside.

**Copy the slide at the cursor as a picture** in **Ctrl+K** copies the part of the page you are in. Lines of `---` set the parts apart; without them it is the whole page.

## Your files

Each page is a file in **Daylayer Notes** in your Documents folder: `.md` for pages, and `.txt`, `.json` or the ending of its language for the others. Pages inside `Trip.md` are in the folder `Trip`. A page is saved about a second after you type, and gets the first line as its name when you leave it. Other editors can change the files too. If a page changes there while you type in it here, Daylayer keeps the other version in a second file with "conflict" in its name.

Files from other folders open in tabs too, with **Ctrl+O**, by dropping them on the window, or with `daylayer notes <file>` in a terminal. They are written only when you save them.

Daylayer does not sync notes and cannot print them yet. Your own backup or sync program can sync them, as they are ordinary files.
