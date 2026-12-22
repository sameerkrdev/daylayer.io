// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QStringList>

namespace daylayer::app {

// `daylayer extension new|check|run ...`, for those who write one (AUT-040). `typed` is what comes
// after "extension". Needs a QCoreApplication; gives the exit code. Nothing is sent to the
// Daylayer that runs.
[[nodiscard]] int runExtensionTool(const QStringList& typed);

} // namespace daylayer::app
