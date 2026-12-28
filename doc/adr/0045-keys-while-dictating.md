# 0045 — Enter and Escape while a dictation listens

- **Status:** Accepted (by the maintainer, 2026-12-28)
- **Date:** 2026-12-28
- **Deciders:** the maintainer

## Context

A dictation ends with its own hotkey or with a click on the pill. As the pill gets smaller and shows only how loud it is, the user needs keys: Enter to finish and Escape to cancel, as in other dictation programs. The pill cannot have the keyboard, because the text goes to the window that has it ([ADR 0022](0022-local-reading-and-dictation.md)). So the keys are pressed in another app, and rule 2 of AGENTS.md forbids to look at those.

## Options

- **A. Only the hotkey and the buttons.** No new right, but the buttons always have to be on screen.
- **B. Watch the keyboard while it listens.** Sees every key. Not acceptable.
- **C. The companion asks GNOME for these keys as shortcuts, for as long as it listens.** GNOME tells only that one of them was pressed. The app does not get that press.

## Decision

Option C, through the optional companion only. Rule 2 gets this exception:

- Only Enter (also on the number pad) and Escape, or with Ctrl, as the user chose in the settings of Dictation. The caller cannot name other keys. "None" turns it off.
- Only from the moment the microphone is on until it is off. The pill is on screen all that time.
- The companion gives the keys back after the first press, when the dictation ends in any other way, when Daylayer goes, when the extension is turned off, and after 21 minutes in any case (a dictation lasts 20 at most).
- Nothing is kept or sent on but that the dictation is to finish or to be cancelled.

A past dictation that the user picks in "Past dictations" is typed as an answer or a snippet is ([ADR 0024](0024-typing-answers-and-translations.md)).

## Consequences

- While it listens, Enter and Escape do nothing in the app in front. Who needs them there chooses Ctrl with them, or none.
- Without the companion, or with one from before this change, the keys do nothing. Without it the pill always shows its buttons. An older companion is not noticed: the buttons then show under the pointer only, until the next login.
- Holding a key to talk stays left out: it needs to see when a key is let go.
- Run in a private GNOME on 2026-12-29, with a synthetic voice and GNOME Text Editor: Enter finished without a new line, Escape cancelled, and both worked in the app again afterwards. Not run with a real microphone, nor with Ctrl.
