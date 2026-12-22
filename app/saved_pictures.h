// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

// Tidying old screenshots by themselves (CAP-060 to CAP-062), while the user has that on. The
// list of what Daylayer saved is a file only the user can read, in the data folder. Main thread.
namespace daylayer::app::saved_pictures {

// Call right after a screenshot was written. Does nothing while tidying is off.
void remember(const QString& path);
// Moves those past the chosen age to the desktop's trash. Returns how many went.
int tidy();
// Whether `path` is one that would go one day; `kept` says whether the user keeps it.
[[nodiscard]] bool isListed(const QString& path, bool& kept);
void keep(const QString& path, bool kept);

} // namespace daylayer::app::saved_pictures
