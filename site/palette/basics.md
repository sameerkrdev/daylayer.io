---
description: Type a few letters of what you want. Press Enter.
icon: magnifying-glass
---

# Find and start anything

Open the palette with **Ctrl+Alt+Space**. It finds:

* apps, and their extra actions such as "New private window"
* files and folders by name, at any depth, in your home folder and on mounted drives. System and build files are left out at first: packages and build output such as `node_modules`, `.git` and caches, programs' own data, the trash, Windows and macOS system folders on drives, and files such as `*.pyc`. In **Settings**, **Files**, you can turn that off, leave out more, find hidden files too, or search the whole computer
* Daylayer's own tools and system commands
* pages of the system settings
* your snippets, quick links, groups, projects and scripts
* SSH hosts from `~/.ssh/config`
* browser bookmarks, if you turn them on in Settings
* AppImages and apps in other folders, once you add the folder in **Settings**, **Apps**

While you have typed nothing, your favourites, what you use most and your last files are listed, then all commands and apps by name.

When nothing fits, or below the results, **Use “…” with** offers your words to other places, such as a web search. The button beside it opens **Settings**, **Launcher**, where you choose and order them.

## Signs

A sign at the start of the search asks one feature alone:

| Type | You get |
|---|---|
| `>` | Run a command in the terminal |
| `:` | Emoji |
| `@` | Ask AI |
| `??` | Search the web |
| `!` | Search one site, such as `!yt lofi` |
| `/` or `~/` | Files, from that folder on |
| `?` | Everything you can type |

When the feature is off, the palette offers to turn it on. `:` and two letters also list emoji in the text of a snippet and in the AI chat.

What you use most comes first. Daylayer also learns which result you choose for a word. It keeps only counts, on your computer; **Forget the learned words** clears them. You do not need to type exact names: `vsc` finds Visual Studio Code.

## Do more with a result

Press **Ctrl+K** for all actions, and type to filter them. For an app, for example:

| Action | What it does |
|---|---|
| Open with arguments... | Starts the app with extra words, such as a file or an option |
| Add to favourites | Keeps it at the top |
| Move up, Move down | Changes the order of the favourites |
| Configure... | [Sets an alias or a hotkey](../get-started/shortcuts.md), or adds it to a group that starts several things together |
| Hide from the palette | Leaves it out. **Settings**, **Shortcuts** brings it back |
| Open its settings | Opens the page of its feature |
| Restart | Quits it and starts it again. **Restart the app in front** does it for the app you were in |
| Uninstall... | Removes the app, after asking |

Some actions, such as **Open with...** and **Configure...**, have more under them, marked with ›. **Right** or **Enter** opens them, **Left** or **Esc** goes back.

## Groups

A group starts several apps, files or links at once, for example everything you need for work. Press **Ctrl+K** on the first one, choose **Configure...**, **Add to a group...** and type a name. Then search for that name.

Windows open where your desktop puts them; a group does not remember positions.

## Quick links

A quick link is an address or folder with a name. Turn on **Quick links** in **Settings**, then search for **New quick link** and fill in the form; an emoji as its icon and tags are optional. Put `{query}` in the address where your words should go:

```text
https://github.com/search?q={query}
```

For more than one blank, give each a name. Each word you type fills the next one, and the last takes the rest. With a link named `ghr` set to `https://github.com/{owner}/{repo}`, typing `ghr qt qtbase` opens `https://github.com/qt/qtbase`.

A blank can have a default and choices: `{argument name="lang" default="en" options="en, de, fr"}`. **Fill in its fields...** in **Ctrl+K** asks for each blank and lists the choices; it is what **Enter** does when there are some. The other [placeholders](text.md#placeholders), such as `{clipboard}` and `{date}`, work in links too. Opened from its row or its own shortcut without words, a link with blanks takes the text you selected, or else what you copied.

Search for **Quick links** to see all of them. **Ctrl+E** edits one, **Ctrl+.** pins it, **Ctrl+D** makes a copy, **Ctrl+X** deletes it, and Ctrl+K also chooses the app that opens it. **Ctrl+P** shows one tag. **Export quick links** and **Import quick links** save them to a file and read one back, in Raycast's format too. When you copied an address before **New quick link**, it is in the form already. **Ctrl+Space** shows the whole address and what it asks for.

## Keys

| Keys | What they do |
|---|---|
| Enter, Ctrl+Enter, Alt+Enter | Run the first, second or third action |
| Tab | Ask the AI what you typed, when AI is on |
| Tab, on a result that asks for something | Go to its fields beside the search text |
| Ctrl+Up, Ctrl+Down | Jump between sections |
| Ctrl+Space | Show or hide the preview |
| Page Up, Page Down, Alt+Up, Alt+Down | A page of results up or down |
| Up, on an empty search | Your past searches, one after another. They are forgotten when Daylayer ends |
| Alt+1 to Alt+9 | Run one of the first nine results |
| Ctrl+Shift+Up, Ctrl+Shift+Down | Move a favourite |
| Ctrl+Shift+D | Hide the chosen command |
| Ctrl+Shift+, | Open the chosen command's settings |
| Ctrl+? | Open the guide |
| Esc | Clear the search, then go back, then close |
| Ctrl+Esc | Back to the start |
| Ctrl+, | Open the settings |
| Ctrl+P | Narrow a page that has a list at the right of the search, such as **Search files** |

The round button at the bottom left opens the settings, the guide and more.

For a smaller window, choose **Compact** under **Window mode** in **Settings**, **Look and feel**. Your favourites then show as icons in the bar.

**Return to the start** in **Launcher** decides whether the palette shows your last search when you open it again within some seconds.

**Keyboard** changes some of these keys: Vim style with Ctrl+J and Ctrl+K (the actions then open with Ctrl+Shift+K), Ctrl+[ and Ctrl+] for a page, and Esc to close at once. **Escape closes windows** there is for the settings, Notes and the AI chat. How exactly you have to type names is **Search sensitivity** in **Launcher**; the size of the text is in **General**.

Do you keep apps in a folder of your own? Add it on the **Apps** page in **Settings**.

To tell us about a problem, copy the text of **Diagnostics** first: versions, your desktop and which programs are there, without your name or folders. Then search for **Report a problem**. It opens the project's issue page in your browser and sends nothing itself.
