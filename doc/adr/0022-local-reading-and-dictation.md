# 0022 — Reading pictures and dictation with optional local programs

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev (not yet reviewed)

## Context

The maintainer wants Raycast's text recognition and dictation ([Raycast parity](../21-raycast-parity.md)). Both need recognition engines that Daylayer does not have, and dictated text should go into the app the user is in. [ADR 0015](0015-typing-through-the-input-method.md) allows typing only an emoji or a clip, right after it is picked. Dictated text comes later: Whisper needs seconds, or minutes, after the user has finished.

## Options

For the engines:

- **A. Link Tesseract, ZBar and whisper.cpp.** Best control. Three build dependencies (rule 7), a larger package, and native code reading untrusted pictures inside the resident process.
- **B. Run the programs when they are installed.** No new build dependency, nothing in the resident process, and a crash stays there. The user installs them.
- **C. An online service.** Pictures and voice would leave the computer. Rejected (rule 5).

For the text:

- **D. Show it, and the user copies it.** Works everywhere.
- **E. Type it through the companion's input method.** Needs an exception to rule 2.

## Decision

B, and E with D where E does not work.

The programs, `tesseract`, `zbarimg`, `whisper-cli` or `whisper`, and `pw-record`:

- Looked up when needed, started with an argument list, never bundled, linked or installed by Daylayer. When one is missing, Daylayer says so and shows the command that installs it, to copy.
- Pictures go to them through a pipe. No file is made.
- The recording is a file in `/run/user/<id>/daylayer-dictation`, a folder only the user can open. It is deleted when it is written down, cancelled or fails, and at the next start if Daylayer crashed. Since 2026-12-29 a copy of its last 14 seconds is there too while the user speaks, for the words in the pill; it goes with it. Those words are only shown, never typed. `pw-record` ends when Daylayer does.
- A speech model is downloaded only when the user presses the button that shows its size, from where its makers publish it (huggingface.co for whisper.cpp, openaipublic.azureedge.net for OpenAI's `whisper`). The address, size and SHA-256 are fixed in `core/dictation/dictation.cpp`; a file that differs is deleted. OpenAI's `whisper` runs only with a model that is already there, so it never downloads one by itself.

Rule 2 gets one more exception, for typing dictated text:

- Only through the optional companion, and only the text of the dictation the user has just finished.
- Only into the window that had the keyboard when the user last pressed the dictation keys (or opened the palette to finish), and only if that window had a text box. If it does not have the keyboard when the text is ready, or within 1.5 seconds, nothing is typed and the palette shows the text.
- A small pill is on screen while the microphone is on. It stops after 20 minutes.
- No key presses. Enter is never sent.

## Consequences

- The companion needs no change: its `Type` method already checks the window.
- Holding a key to talk and pressing a key twice are left out. Both need to see key presses outside Daylayer, which rule 2 forbids. The portal and the companion report only that a shortcut was pressed.
- `Dictation::setRewriter()` is the one place where an AI model can rewrite the text later.
- What was read in a picture or a code is untrusted. It is shown as plain text, and a link in a code opens only when the user chooses that.
- Package names differ between systems. Those for Ubuntu were checked with `apt-cache`; those for Fedora and Arch were not.
- None of the recognition programs has been run with Daylayer yet, only stand-ins in the unit tests.
- Since 2027-01-01 the unfinished words may show in the text box too, see [ADR 0047](0047-unfinished-dictation-in-the-text-box.md).

## Later — 2027-01-01

The maintainer asked for a choice between speech models, since better ones keep coming.

- The settings list every model of every program Daylayer can run, and the user picks one. `SpeechProgram`, `speechModels()` and `speechArguments()` in `core/dictation/` are the three places a new one is added.
- New: Whisper `medium` and `large`, and Telegram's TinyASR, with one model of about 35 MB for each few languages. TinyASR is a library. The program that runs it, `tinyasr`, is made by someone else and found on PyPI. It is optional, and runs with `--offline`, so it never downloads by itself.
- **Your own Whisper model** is any file whisper.cpp can read, chosen by the user. Daylayer checks only how the file starts.
- **Not tested:** the real `tinyasr` program. Its arguments are from its source code, version 0.3.0; the tests use a stand-in.
