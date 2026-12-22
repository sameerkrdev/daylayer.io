# 0038 — Touchpad gestures in the companion

- **Status:** Accepted (by the maintainer, 2026-12-22)
- **Date:** 2026-12-22
- **Deciders:** the maintainer

## Context

GNOME gives three and four fingers the same fixed swipes: sideways for the desktops, up for the overview and the apps. There is no setting for them. The maintainer wants to choose what each gesture does, as extensions for gestures offer.

AGENTS.md rule 2 forbids reading `/dev/input`, hidden hooks and made-up input.

## Options

- **A. A program of its own that reads the touchpad.** It needs the user in the `input` group, which lets every program read every key. Refused.
- **B. The companion looks at the events GNOME Shell gets anyway.** Mutter sends the shell each gesture with three or four fingers. An extension can see them before GNOME's own trackers.

## Decision

Option B, in `gestures.js`. The part that turns events into gestures, `gesturelogic.js`, knows nothing of the shell and is tested with Node.

- Swipes in four directions, pinching and spreading, resting shortly, and resting longer, each with three and with four fingers. Two fingers are never looked at: they belong to the apps.
- Only a gesture the user gave something else is kept from GNOME. All others stay GNOME's. With nothing changed, nothing listens at all.
- Desktops and the overview follow the fingers through GNOME's own movements. Windows are GNOME's own Alt+Tab switcher, of the kind and with the desktops the user's Alt+Tab has. Volume, brightness and snapping are ours. Other actions happen once, after a short way.
- An action can be a command of Daylayer. The companion sends its id as it does for a shortcut, and Daylayer runs it only if the user gave that command to a gesture, a corner or keys.
- Events are not stored, logged or sent to Daylayer. Only the id of the chosen command is.
- An error ends that one gesture, and the next one is tried again. (Until later on 2026-12-22 it turned all of them off until the settings were sent again.)

**Left out:** back and forward, the next tab, and closing a tab. An app takes these only as keys, so the companion would have to make up key presses, which rule 2 forbids. Closing the whole window is there, as GNOME has a call for it.

As in ADR 0037, following the fingers calls methods of GNOME Shell that start with an underscore (`_gestureBegin`, `_switchWorkspaceBegin` and those that belong to them, and `_select` and `_finish` of the Alt+Tab switcher). The same exception to rule 2 covers them.

## Consequences

- Another extension for gestures may take the same event. Daylayer names those it knows and offers to turn one off.
- With "Tap to click" on, a quick tap with three fingers is a middle click before it is a gesture. The settings say to rest a moment longer.
- A swipe reaches the shell only after libinput has counted the fingers, so the start is as quick as GNOME's own, not quicker.
- Nothing was tried on a touchpad. What a "hold" of a real touchpad looks like comes from the documentation.
