---
description: Save your settings to a file, restore them, or share them between computers.
icon: box-archive
---

# Back up and restore

Open **Settings**, **General**, **Backup and network**, **Back up and restore**, or search for **Back up or restore** in the palette.

## Make a backup

Tick what goes in and press **Save to Downloads**. You get one file that only your user can read.

| Part | What is in it |
|---|---|
| Settings | Everything in the settings window |
| Aliases, Keys, Favourites and groups | What you set for commands, with hidden commands and fallback scripts |
| Snippets, Quick links, Themes | Yours |
| List of scripts | Their names only. Copy the scripts folder yourself |
| Clipboard history (private) | Texts and file paths, not pictures. Off until you tick it |
| What you did (private) | Reminders, to-do list, pinned answers, and what you use often. Off until you tick it |

Snippets and quick links are not marked private, but you may have written something private in them.

### Lock it with a passphrase

This uses GnuPG, the `gpg` program. Most Linux systems have it. Nobody can open the file without the passphrase, and nobody can get a lost passphrase back. You can open the file without Daylayer too: `gpg --decrypt <file>`.

## Restore

Press **Restore from a file…**. Daylayer first shows what would change, part by part. Nothing has changed yet. Tick what you want and press **Restore what is ticked**.

What you tick replaces what is there. The clipboard history is different: old texts are added to it.

Before it changes anything, Daylayer saves the present state in `~/.local/share/daylayer/backups`. That copy holds the private parts too, and is not locked. The newest five are kept. **Undo…** opens the last one.

## Back up by itself

Choose **Daily**, **Weekly** or **Monthly**, a folder and how many to keep. These backups leave out the private parts, and they are not locked. Daylayer must be running when one is due; otherwise it makes one the next time it runs.

## The same settings on two computers

Daylayer has no cloud. Choose a folder that another program already syncs, such as Syncthing or Nextcloud. Then restore from that folder on the other computer. This is not live: you restore when you want to. Each computer removes only its own old files.
