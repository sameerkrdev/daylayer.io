# 0049 — Moving the items of the top bar

- **Status:** Accepted (by the maintainer, 2027-01-01)
- **Date:** 2027-01-01
- **Deciders:** the maintainer

## Context

The maintainer asked for a way to move and reorder everything in GNOME's top bar: GNOME's own items, Daylayer's, and those of other extensions. GNOME has no setting and no exported method for it. An extension can only say where its own item goes. [ADR 0040](0040-customising-the-desktop.md) already lets the companion move the clock and hide Activities.

## Options

- **A. Only Daylayer's own items.** Needs nothing new, but the items people want to move are mostly others.
- **B. Recommend another extension for it.** One more to install, and it would fight with the clock's place.
- **C. The companion moves the items between the bar's three boxes.** It uses `Main.panel.statusArea` and the boxes `_leftBox`, `_centerBox` and `_rightBox`, which GNOME does not promise to keep.

## Decision

Option C, in the optional companion only. Rule 2 of AGENTS.md gets this exception:

- Only the place of an item changes. Nothing is hidden, destroyed, renamed or read beyond its name and whether it shows.
- Only the order that the user made in **Customise → Top bar**. Without one nothing is touched.
- New items stay where they come, next to the neighbour they have.
- Everything goes back to its place when the user presses **Put back**, when Customise is off, when Daylayer ends and when the extension is turned off.
- When another extension keeps moving the items back, the companion stops after 20 times in 10 seconds.

The order is kept on this computer and is not part of a saved look, as another computer has other items.

## Consequences

- The clock's place in Customise and in a look moves the clock within the order.
- An app's icon is known by the name that the app gives it. Apps made with Electron all use the same, so they are known by their app, when GNOME knows it.
- A GNOME that renames the boxes turns this part off and leaves the rest of the companion alone.
