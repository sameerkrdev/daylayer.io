// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

namespace daylayer::core {

// Names that the settings and cache folders of an app may have (CMD-049): its desktop file id
// without ".desktop", the id's last part ("org.gnome.Nautilus" gives "nautilus") and its
// program's file name. Lower case, three letters or more, and never a folder that many apps
// share, such as "applications" or "gnome-shell".
[[nodiscard]] QStringList leftoverNames(const QString& desktopId, const QString& program);

// The folders right inside `roots` whose name is one of `names`, ignoring case.
[[nodiscard]] QStringList leftoverFolders(const QStringList& names, const QStringList& roots);

} // namespace daylayer::core
