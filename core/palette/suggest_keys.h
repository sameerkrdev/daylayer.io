// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

namespace daylayer::core {

// Free keys that are easy to remember for a command called `title`: Ctrl+Alt and one of its
// letters, the first letters of its words before the others. Empty when all are in `taken` or
// known to belong to the desktop.
[[nodiscard]] QString suggestKeys(const QString& title, const QStringList& taken);

} // namespace daylayer::core
