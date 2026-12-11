---
description: Find, preview, rename, convert and move files.
icon: folder
---

# Files

Type part of a name. Press **Ctrl+Space** for a preview.

* `~/` or `/` starts browsing folders.
* **Search files** looks for names only.
* **Search inside files** looks for words in documents. It uses GNOME's own index.
* **Recent files** lists what you opened lately.
* **Screenshots and recordings** lists your captures.

## Work on a file

Press **Ctrl+K** on a file, or copy it in your file manager and choose **Use the copied text**.

| Kind | Actions |
|---|---|
| Any file | Open with, show in its folder, rename, duplicate, move, copy, compress to ZIP, SHA-256 checksum, move to trash |
| Picture | Convert to PNG, JPEG or WebP; make it at most 1920 or 800 pixels long |
| Video | Make a smaller MP4, make a GIF, save the sound as MP3 |
| Archive | Extract here |
| Several PDFs | Join into one |

Converting makes a new file beside the old one. Nothing is overwritten.

{% hint style="info" %}

Video needs `ffmpeg`, and joining PDFs needs `pdfunite`. Those two are not tested yet.

{% endhint %}

## Work on many files

Choose **Add to the file collection** for each one, even from different searches. Then open **File collection** and choose **Work on all**.
