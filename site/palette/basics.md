---
description: Type a few letters of what you want. Press Enter.
icon: magnifying-glass
---

# Find and start anything

Open the palette with **Ctrl+Alt+Space**. It finds:

* apps, and their extra actions such as "New private window"
* files and folders by name, at any depth, hidden ones too, in your home folder and on mounted drives. System and build files are left out at first: packages and build output such as `node_modules`, `.git` and caches, programs' own data, the trash, Windows and macOS system folders on drives, and files such as `*.pyc`. In Settings, Command palette, you can turn that off, leave out more, or search the whole computer
* Daylayer's own tools and system commands
* pages of the system settings
* your snippets, quick links, groups, projects and scripts
* SSH hosts from `~/.ssh/config`
* browser bookmarks, if you turn them on in Settings

What you use most comes first. You do not need to type exact names: `vsc` finds Visual Studio Code.

## Do more with a result

Press **Ctrl+K** for all actions. For an app, for example:

| Action | What it does |
|---|---|
| Open with arguments... | Starts the app with extra words, such as a file or an option |
| Add to favourites | Keeps it at the top |
| Set an alias... | Gives it a short name |
| Set a keyboard shortcut... | Gives it keys |
| Add to a group... | Starts several things together |
| Uninstall... | Removes the app, after asking |

## Groups

A group starts several apps, files or links at once, for example everything you need for work. Press **Ctrl+K** on the first one, choose **Add to a group...** and type a name. Then search for that name.

Windows open where your desktop puts them; a group does not remember positions.

## Quick links

A quick link is an address or folder with a name. Search for **New quick link**. Put `{query}` in the address where your words should go:

```text
https://github.com/search?q={query}
```

For more than one blank, give each a name. Each word you type fills the next one, and the last takes the rest. With a link named `ghr` set to `https://github.com/{owner}/{repo}`, typing `ghr qt qtbase` opens `https://github.com/qt/qtbase`.
