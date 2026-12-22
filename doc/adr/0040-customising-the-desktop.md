# 0040 — Customising the desktop

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

Users want one place to change how the desktop looks: mode, accent, wallpaper, dock, top bar, blur, themes, fonts and whole looks. On GNOME they now need GNOME Settings, Tweaks, the preferences of a dock and several extensions.

GNOME and the docks keep most of it in GSettings. For the rest (opacity and blur of the top bar, where the clock is, corners and growing icons of the dock, a shell theme, animation speed) there is no setting. Only code inside GNOME Shell can do it.

A customisation tool can also do harm: it can leave a desktop that nobody can put back, and shared looks are files from strangers.

## Options

- **A. GSettings only.** Safe and small. No blur, no bar, no shell theme: most of what people ask for.
- **B. Tell users to install extensions** (Blur my Shell, Just Perfection, User Themes). Nothing to build, but nothing works together, and looks cannot be saved whole.
- **C. Write `gtk.css` and shell style sheets.** It would change apps too, but it writes into the user's own files and breaks with each GNOME version.
- **D. GSettings where a key exists, and the companion for the rest.** More code inside GNOME Shell, idle until it is asked.

## Decision

Option D.

**Settings.** `core/look/look_settings.*` holds a table of every setting that may change, with its type, range or choices. Nothing outside the table is used or written. The settings are read with `gsettings list-recursively` and written with `gsettings set`, always as a list of arguments. A key that this desktop does not have, or has with another type, is not shown.

**Putting back.** Before the first change of a setting, its value is saved in Daylayer's own settings. "Put everything back" sets all of them. Undo takes back single changes until Daylayer ends.

**Looks.** A look is a small JSON file with values for settings in the table. Reading is strict: an unknown field, setting or value refuses the file. It can name themes and pictures of this computer, never a command or an address. What is not installed is left out, and the user is told. Imported looks are only added to the list. An exported look leaves out wallpaper from the home folder, as the path tells the user's name.

**The companion.** `SetLook` takes the settings as JSON from Daylayer only. All of it is in `look.js`, with the sums in `lookMath.js`, which Node can test. It:

- adds inline style to the top bar, the dock's background, quick settings, the calendar, notifications and app folders, after whatever style is there;
- puts blurred copies of the wallpaper, or of the windows, right below those parts with GNOME's own `Shell.BlurEffect`. The copies stay on the graphics card; no picture is read, kept or sent;
- moves the clock, hides Activities and slides the top bar away;
- scales the dock's icons under the pointer;
- sets the shell's style sheet, only to `gnome-shell/gnome-shell.css` of a theme in the usual folders;
- sets the shell's slow-down factor.

It replaces one method, `AppFolderDialog.popup`, through GNOME's `InjectionManager`, and calls the original.

Each part starts by itself. One that fails is undone and logged once, and the others go on. All of it is undone when the feature or the extension is turned off, when Daylayer ends, and on the lock screen. Nothing is written to disk, so nothing is left after a crash of GNOME Shell.

**Other extensions.** Daylayer names those that do the same. It turns one off only when the user presses the button next to its name.

No rule of AGENTS.md is weakened. The companion's scope from [ADR 0004](0004-gnome-companion-extension.md) grows by the look of the shell.

## Consequences

- One window for all of it, and looks that can be saved and shared.
- The companion touches private parts of GNOME Shell (`_leftBox`, `_rightBox`, `_bannerBin`, `_viewBox`) and the actor names of Ubuntu Dock and Dash to Dock. Each new GNOME version needs a check of `look.js`. A part that no longer fits turns itself off.
- What the companion does lasts only while Daylayer runs. At login the top bar shows GNOME's look for a moment.
- Blur costs power, mostly behind the dock, menus and notifications, where it draws the windows a second time. It is off at first and rests on battery.
- Newer GNOME apps (libadwaita) ignore GTK themes. The window says so.
- Not built: free order of the top bar's icons, rounded corners of windows, importing theme archives, pictures of GTK and pointer themes. The reasons are in [the module](../modules/sys.md#customising-the-desktop).
