# 0047 — Unfinished dictated words in the text box

- **Status:** Proposed (the maintainer asked for the behaviour on 2027-01-01)
- **Date:** 2027-01-01
- **Deciders:** the maintainer

## Context

Since 2026-12-29 the pill shows the words while the user speaks, and the app gets the text at the end (AI-224). The maintainer wants the words to appear in the app's own text box at once. They still change while more is said, so they cannot be typed as finished text. Rule 2 of AGENTS.md allows the companion to type dictated text ([ADR 0022](0022-local-reading-and-dictation.md)), but only the finished one.

## Options

- **A. Keep them in the pill.** No new right, but the user looks at two places.
- **B. Type them, then delete and type again.** Needs made-up Backspace presses and can delete the user's own text. Not acceptable.
- **C. Show them as preedit text through GNOME's input method**, as input methods for Chinese or Japanese do. The app draws them underlined and does not count them as its text until they are committed.

## Decision

Option C, through the optional companion only. Rule 2 gets this exception:

- Only while a dictation that types into the app listens, and only in the window that had the keyboard when its hotkey was pressed.
- Only in a plain text box or a terminal. Never in a password, PIN or other hidden field.
- The words are replaced as they change. The finished text takes their place at the end. Escape, a failure, or Daylayer going away clears them.
- At most the last 1000 characters are shown, as a Wayland message is small. The finished text is whole.
- The companion keeps and logs nothing of it, and reads nothing from the app for it.

Where the app has no such text box, the words stay in the pill as before.

## Consequences

- An app may act on preedit text, for example to offer completions. That is the app's own behaviour.
- Apps that run through XWayland, and some built on Electron, do not take part; they keep the pill.
- Run in a private GNOME 50 on 2027-01-01 with a synthetic voice and GNOME Text Editor: the words appeared, were corrected, went on for more than 14 seconds, were replaced by the finished text, and Escape cleared them. Not tested: a real microphone, a terminal, a password box, other apps.
