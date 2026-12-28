---
description: Copy text and read QR codes from anything on your screen.
icon: text
---

# Text from pictures

Copy text you cannot select: in a video, a picture, a scanned page or an error window.

## Set it up

1. Open **Settings**, choose **Text from pictures** and turn it on.
2. If a program is missing, the page shows the command that installs it. Press **Copy the command** and run it in a terminal. Daylayer never installs anything itself.

| Program | Reads |
|---|---|
| [Tesseract](https://github.com/tesseract-ocr/tesseract) | Text |
| [zbarimg](https://github.com/mchehab/zbar) | QR codes and barcodes |

Both are free and work on your computer. One of them is enough to start.

## Copy text from the screen

Press **Ctrl+Alt+O**. The screen freezes. Drag over the text and let go. The text is on your clipboard. No picture is saved.

## Copy text from a picture

| Where | How |
|---|---|
| **Screenshots and recordings** in the palette | **Ctrl+K**, **Copy the text in it** |
| A picture file in the palette | Its file tools, **Copy the text in it** |
| Clipboard history | **Ctrl+K** on the picture, **Copy the text in it** |
| Image editor | **Copy text** in the toolbar |

## QR codes and barcodes

A code is read in the same places. Daylayer shows what it says, and you choose **Copy** or **Open the link**. It never opens a link by itself.

## Find pictures by their text

Turn on **Text recognition** in **Settings**, **Screenshots** or **Clipboard history**. Daylayer then reads your newest 1,000 screenshots and the pictures in the clipboard history, one after the other. Type a word to find them, or `text:invoice` to look at the text alone.

The text is kept in a file only you can read. **Delete the text** or turning the switch off removes it.

## Languages

**Automatic** reads your system's language and English. Choose others on the settings page. More languages come as packages, such as `tesseract-ocr-deu` for German on Ubuntu.

{% hint style="warning" %}

New, and tested only with stand-ins for Tesseract and zbarimg. Check the text before you rely on it.

{% endhint %}
