# What Raycast has and Daylayer does not

State: 2026-12-22. This is the short list of Raycast features that Daylayer cannot match, or matches only in part, with the reason and what to use instead. The full comparison, row by row, is [21-raycast-parity.md](21-raycast-parity.md).

"Companion" is the optional GNOME extension ([ADR 0004](adr/0004-gnome-companion-extension.md)). "Rule" is a hard rule in [AGENTS.md](../AGENTS.md).

## GNOME or Wayland does not allow it

| Raycast feature | Why not | Use instead |
|---|---|---|
| Hotkeys on a double-tapped or single modifier, left and right apart | A program would have to read every key; GNOME offers no such shortcut | A normal combination, or Caps Lock as Hyper (SYS-059) |
| Quick press of Hyper as Escape | It needs the timing of raw key events | Hyper on its own |
| Hold a key to talk | The shortcut portal and GNOME do not give Daylayer the release of the key in a way it may use (ADR 0022) | Press once to start, once to finish |
| `:` emoji completion in any app | It needs every key the user types | Ctrl+Alt+E; `:` works inside Daylayer's notes (NOT-072) |
| Choosing the screen the palette opens on | A Wayland client does not choose its position | GNOME places it |
| Paste a picture or formatted text into another app | GNOME's input method carries only plain text, and synthetic Ctrl+V is not allowed (ADR 0015) | Copy it and press Ctrl+V |
| `{cursor}` in snippets | The input method cannot move the caret of another app (ADR 0015) | The caret stays at the end |
| Press Enter after a dictation | A line break typed for the user would send a message; synthetic keys are not allowed | Press Enter |
| Space and capital by the text before the cursor | The companion tells where the cursor is, never the text (ADR 0015) | Tidying by rules, or rewriting with AI |
| Copy a dictation in the background | GNOME gives the clipboard only to a program with the keyboard | It is typed, or shown in the palette where Enter copies it |
| Search the menu bar of the app in front | Wayland gives no access to other apps' menus | None |
| Turn the screen off, screen saver | GNOME offers no call for the first that programs may use, and has no screen saver | Lock the screen |
| Share sheet | GNOME has no share sheet or share portal | Copy the file, or Open with |
| Icon in the panel, on plain GNOME | GNOME has no place for such icons without another extension | Daylayer offers its icons where a place exists (CMD-140, CMD-187) |
| Taking Super+. for the emoji window | GNOME gives it to IBus, and Daylayer does not change another program's keys | Free it in IBus's preferences first, or use other keys |
| Gestures for back, forward, the next tab and closing a tab (not in Raycast; asked for with INP-100) | An app takes them only as keys, and the companion makes up no key presses (rule 2, [ADR 0038](adr/0038-touchpad-gestures.md)) | Many browsers go back and forward with two fingers themselves; a gesture can close the whole window |
| The overview's dash at the left or right, another app grid (not in Raycast; asked for with WRK-114) | GNOME's overview would have to be replaced, and each GNOME release would break it ([ADR 0037](adr/0037-desktops-in-the-companion.md)) | The dash at the top or none; Ubuntu Dock can stand at a side |
| A plain letter or arrow as a shortcut on its own (not in Raycast; asked for with INP-120) | It would be lost for typing in every app | It can be the second step, as in Super+W then T |

What needs the companion works in part without it: typing into apps, windows, blocked apps, hiding an app by its own keys, and dictation styles per app. Daylayer then copies, or says what is missing.

## It needs Raycast's servers

Daylayer has no account and no cloud of its own (decided by the maintainer, [09-progress.md](09-progress.md)).

| Raycast feature | Use instead |
|---|---|
| Cloud Sync of settings, notes, snippets and chats; list of devices | Scheduled backups to a folder that another program syncs (CMD-082); notes are ordinary files |
| Teams: shared snippets, quick links, commands and private extensions; single sign-on and admin rules | Export and import as JSON files |
| Raycast AI: its own models, automatic choice between them, credits | Ollama, a server of your own, your own key, or Claude Code (ADR 0017) |
| Cloud dictation | Whisper on this computer (ADR 0022) |
| Sharing a command as a raycast.com link | The JSON export |
| Image generation in chat | None |

## It belongs to another platform

| Raycast feature | On Linux |
|---|---|
| iPhone app, its keyboard and widgets | None; Daylayer is for the desktop |
| Apple Contacts, Shortcuts, Maps travel time, Universal Clipboard | None in Daylayer; KDE Connect shares a clipboard with a phone |
| Finder's selection, package contents, bundle IDs | None |
| Windows Run dialog, run as administrator, Auto HDR | `>` runs a command in the palette; GNOME manages workspaces |
| Imports from macOS dictation apps | None |

## Our own rules say no

| Raycast feature | Why not | Use instead |
|---|---|---|
| Favicons, link pictures and icons from an address | Fetching them is a request the user did not start (rule 5) | An emoji, a letter or a picture file; a page's title from the bookmarks |
| Live translation while typing | Each pause would send the text to a service (rule 5) | Ctrl+Enter sends it (CMD-114) |
| Weather "here" | It needs the location, which Daylayer does not ask for | Name the place |
| Refreshing inline scripts all the time | Scripts would run unseen in the background | They run again while the palette is open (CMD-147) |
| Accepting or joining meetings by itself | Daylayer does nothing in the user's name without a key press | A reminder with a Join button (CMD-065) |
| Proxy with a password | The settings file would show it | A proxy without a login, or the system's |
| Regenerating a past dictation | The sound is deleted once it is written down (ADR 0022) | Dictate it again |
| Searches kept after a restart | Daylayer keeps words with counts, not whole searches, and only in its own file (CMD-130) | Up shows the searches since it started |

## The maintainer said no

| Raycast feature | Use instead |
|---|---|
| Flight tracker | A web search |
| Stock prices | A web search; currencies and crypto prices are built in |

## Not yet

Nothing here is impossible. It is not built, or only in part.

| Raycast feature | State |
|---|---|
| Accept or decline an invitation | The calendar app does it |
| Focus: blocking websites everywhere | With Daylayer's browser extension (CMD-183), not in private windows, and not in most Flatpak and Snap browsers |
| The browser extension in a store | Loaded by hand for now; Firefox forgets an unsigned one when it closes |
| Wider cards | All cards have one width; extensions can fill one (AUT-033) |
| Raycast's own extensions | They need Raycast's API. Extensions for Daylayer are written with its own kit (AUT-040) |
| Holding an extension to the hosts it names | bubblewrap gives the whole network or none ([ADR 0034](adr/0034-extension-sandbox.md)). The store page says so |
| Contacts | None |
| Coloured expressions in the search field | Qt's one-line field cannot colour parts of its text |
| One microphone kept ready | It starts with the dictation |
| How much of a Claude Code plan is used | `/usage` in Claude Code itself; there is no documented way to read it without a question to the model |
| A token for each program that uses `daylayer mcp` | A switch per tool and a log. A token would protect nothing: programs of the same user can read each other's ([ADR 0030](adr/0030-mcp-sign-in-and-more-tools.md)) |
| Dictation style per website; the window's content as context | Per app (AI-151) |
| Shortcut set per physical key | By the letter |
| Extra certificate authority | Daylayer trusts what the system trusts |
| Themes from other people | Daylayer has a gallery of its own; others are shared as files |
| Pictures in link previews that a site keeps on another host | Only the site itself is asked (ADR 0032) |
| The meetings of the day under the top bar's text | A click opens My schedule |
| Widgets on the desktop without the GNOME extension | GNOME on Wayland gives a program no place below the other windows. The settings page has a button that turns the extension on |
| How busy an Intel graphics card is | The kernel tells it only to administrators, and Daylayer does not ask for their password |
