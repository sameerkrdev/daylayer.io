// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QString>

namespace daylayer::core {

// Keys as Qt writes them ("Ctrl+Alt+E") in the form that the GlobalShortcuts portal wants
// ("CTRL+ALT+e"; see the XDG shortcuts specification).
[[nodiscard]] QString portalTrigger(const QString& keys);
// The same keys as GNOME Shell's grab_accelerator() wants them ("<Control><Alt>e").
[[nodiscard]] QString gnomeAccelerator(const QString& keys);
// The way back, "Ctrl+Alt+E"; empty for keys that Daylayer does not know.
[[nodiscard]] QString keysOfAccelerator(const QString& accelerator);
// The first accelerator of each of an app's shortcuts, or none, by its id, as GNOME Settings
// writes them on the app's page: `gsettings get org.gnome.settings-daemon.global-shortcuts...`.
[[nodiscard]] QHash<QString, QString> appKeys(const QString& written);

// A shortcut is one step, "Ctrl+Alt+E", or two pressed one after the other, "Meta+W, T", as
// QKeySequence writes them (INP-120).
struct KeySteps {
    QString first;
    QString second; // Empty for one step.
};
[[nodiscard]] KeySteps keySteps(const QString& keys);
// Whether a step can be a shortcut without another before it: it has Ctrl, Alt, Super or Hyper, or
// it is a key that types nothing and moves nothing, such as F5, Print or Play.
[[nodiscard]] bool standsAlone(const QString& step);

enum class KeyClash : quint8 {
    None,
    Same,
    StartsOther, // `keys` is the first step of `other`, which would never come to its second.
    OtherStarts, // The other way round.
};
[[nodiscard]] KeyClash keyClash(const QString& keys, const QString& other);

// What GNOME's own keys do, by accelerator as comparable() writes it, out of the lines of
// `gsettings list-recursively <schema>`, or of one of the user's own with a path.
[[nodiscard]] QHash<QString, QString> gnomeKeys(const QString& listing);
// "<Super><Shift>Left" and "<Shift><Super>left" are the same keys.
[[nodiscard]] QString comparable(const QString& accelerator);

} // namespace daylayer::core
