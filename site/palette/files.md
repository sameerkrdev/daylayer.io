---
description: Find, preview, rename, convert and move files.
icon: folder
---

# Files

Type part of a name. Press **Ctrl+Space** for a preview.

* `~/` or `/` starts browsing folders. **Tab** goes into the chosen folder, **Shift+Tab** goes up. **Ctrl+K** there sorts by name, date changed or date created, and shows hidden files.
* **Search files** looks for names, with a preview at the side. While you have typed nothing, it lists what you used lately. **Ctrl+P** picks a type: folders, files, documents, images, videos, audio, archives or code. Type `.pdf` or `ext:pdf` to keep one ending. `~/` or `/` browses folders there too. A switch in **Settings**, **Files** also looks inside files.
* **Search inside files** looks for words in documents. It uses GNOME's own index.
* **Recent files** lists what you opened lately.
* **Screenshots and recordings** shows your captures in a grid. See [Screenshots](../capture/screenshots.md#find-a-screenshot).
* **Read the file names again** picks up a new folder or ignore file at once.

The preview lists a file's name, folder, kind, size, dates and, for pictures, the size in pixels.

## Leave files out

In **Settings**, **Files** you can turn hidden files on and mounted drives off, add folders to search (a network folder too), and leave out names, paths or endings such as `*.log`. **Start again** resets all of it.

Ignore files work as `.gitignore` does:

* `~/.config/daylayer/ignore` for everything. `~/` there means your home folder.
* A `.daylayerignore` or `.ignore` file in a folder, for what is in it.

**Leave out of the search**, on a found file, adds it to `~/.config/daylayer/ignore`. Delete the line to find it again.

## Work on a file

Press **Ctrl+K** on a file, or copy it in your file manager and choose **Use the copied text**.

| Kind | Actions |
|---|---|
| Any file | Open with, show in its folder, rename, duplicate, move, copy, compress to ZIP, SHA-256 checksum, save as a quick link, move to trash |
| Picture | Convert to PNG, JPEG or WebP; make it at most 1920 or 800 pixels long |
| Video | Make a smaller MP4, make a GIF, save the sound as MP3 |
| Archive | Extract here |
| Several PDFs | Join into one |

| Keys on a file | What they do |
|---|---|
| Ctrl+O | Open with another app |
| Ctrl+Alt+Enter | Open a terminal there |
| Ctrl+S | Save as a quick link |
| Ctrl+Shift+. | Show or hide hidden files, while browsing |

Converting makes a new file beside the old one. Nothing is overwritten.

{% hint style="info" %}

Video needs `ffmpeg`, and joining PDFs needs `pdfunite`. Those two are not tested yet. The type filter, ignore files and Tab are not tested by hand yet.

{% endhint %}

## Work on many files

Choose **Add to the file collection** for each one, even from different searches. Then open **File collection** and choose **Work on all**.
