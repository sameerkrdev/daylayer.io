// SPDX-License-Identifier: GPL-3.0-or-later
#include "leftovers.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>

namespace daylayer::core {

using namespace Qt::StringLiterals;

QStringList leftoverNames(const QString& desktopId, const QString& program) {
    // Folders that belong to the desktop or to many apps at once.
    static const QSet<QString> shared{
        u"applications"_s, u"autostart"_s, u"dconf"_s, u"desktop"_s, u"flatpak"_s, u"fonts"_s,
        u"gnome-shell"_s, u"gtk-3.0"_s, u"gtk-4.0"_s, u"icons"_s, u"keyrings"_s, u"mime"_s,
        u"pulse"_s, u"recently-used.xbel"_s, u"sounds"_s, u"systemd"_s, u"themes"_s, u"trash"_s,
        u"daylayer"_s, u"env"_s, u"bin"_s, u"python3"_s, u"java"_s, u"sh"_s, u"bash"_s,
        u"flatpak-spawn"_s, u"snap"_s, u"gjs"_s, u"electron"_s,
        // Words too plain to be one app's: "org.gnome.Settings" must not take ~/.config/settings.
        u"settings"_s, u"files"_s, u"terminal"_s, u"software"_s, u"config"_s, u"cache"_s, u"data"_s,
        u"share"_s, u"state"_s, u"local"_s, u"common"_s, u"default"_s, u"app"_s};
    QString id = desktopId.toLower();
    if (id.endsWith(u".desktop")) {
        id.chop(8);
    }
    QStringList result;
    for (const QString& name :
         {id, id.section(u'.', -1), QFileInfo(program).fileName().toLower()}) {
        if (name.size() >= 3 && !shared.contains(name) && !result.contains(name)) {
            result.append(name);
        }
    }
    return result;
}

QStringList leftoverFolders(const QStringList& names, const QStringList& roots) {
    QStringList result;
    for (const QString& root : roots) {
        const QFileInfoList folders =
            QDir(root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden);
        for (const QFileInfo& folder : folders) {
            if (!folder.isSymLink() && names.contains(folder.fileName().toLower())) {
                result.append(folder.filePath());
            }
        }
    }
    return result;
}

} // namespace daylayer::core
