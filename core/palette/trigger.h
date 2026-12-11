// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace daylayer::core {

// Keys as Qt writes them ("Ctrl+Alt+E") in the form that the GlobalShortcuts portal wants
// ("CTRL+ALT+e"; see the XDG shortcuts specification).
[[nodiscard]] QString portalTrigger(const QString& keys);

} // namespace daylayer::core
