// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace daylayer::core {

// How to install an optional program, to show and copy; Daylayer never runs it. `osRelease` is the
// text of /etc/os-release. Empty where the package's name is not known.
[[nodiscard]] QString installCommand(const QString& program, const QString& osRelease);

} // namespace daylayer::core
