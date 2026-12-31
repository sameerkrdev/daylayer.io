// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_identity.h"
#include "core/palette/desktop_entry.h"
#include "launch.h"
#include "preferences.h"
#include "sources.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QMimeDatabase>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
#include <utility>

namespace daylayer::app::sources {

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kMaxDesktopFile = 1 << 20;

QString run(const core::DesktopEntry& entry, const QString& exec) {
    const QStringList command = core::execArguments(entry, exec);
    return entry.terminal ? launch::inTerminal(command, false, entry.workingDirectory)
                          : launch::start(command, entry.workingDirectory);
}

PaletteItem appItem(const QString& id, const core::DesktopEntry& entry) {
    QList<PaletteAction> actions{{.title = tr("Open"), .icon = u"play"_s, .run = [entry] {
                                      return run(entry, entry.exec);
                                  }}};
    for (const core::DesktopEntry::Action& action : entry.actions) {
        actions.append({.title = action.name, .icon = u"play"_s, .run = [entry, action] {
                            return run(entry, action.exec);
                        }});
    }
    actions.append({.title = tr("Show the app's file"),
                    .icon = u"folder"_s,
                    .run = [entry] { return launch::showInFolder(entry.path); },
                    .keys = u"Ctrl+Shift+O"_s});
    actions.append(copyAction(tr("Copy the name"), entry.name));
    actions.append(copyAction(tr("Copy the path"), entry.path));
    PaletteItem result = item(u"app:"_s + id, entry.name, u"app:"_s + entry.icon, actions);
    result.kind = tr("App");
    // What it is, when the name does not already say so ("Files", "File Manager").
    if (entry.genericName != entry.name) {
        result.subtitle = entry.genericName;
    }
    result.keywords = entry.keywords;
    return result;
}

// An app in one file, which has no .desktop file (CMD-120).
PaletteItem appImageItem(const QFileInfo& image) {
    const QString path = image.filePath();
    PaletteItem result = item(
        u"app:"_s + path, image.completeBaseName(), u"icon:grid"_s,
        {{.title = tr("Open"),
          .icon = u"play"_s,
          .run =
              [path] {
                  return QFileInfo(path).isExecutable()
                             ? launch::start({path}, QDir::homePath())
                             : tr("It may not run yet. Show it in the folder, and allow it to run "
                                  "as a program in its Properties.");
              }},
         {.title = tr("Show the app's file"),
          .icon = u"folder"_s,
          .run = [path] { return launch::showInFolder(path); },
          .keys = u"Ctrl+Shift+O"_s},
         copyAction(tr("Copy the path"), path)});
    result.kind = tr("App");
    return result;
}

} // namespace

QStringList appFolders() {
    return QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation) +
           preferences::foldersIn(preferences::appsAlsoIn());
}

QList<InstalledEntry> desktopEntries() {
    const QString locale = QLocale::system().name();
    const QStringList languages{locale, locale.section(u'_', 0, 0)};
    const QStringList desktops =
        qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(u':', Qt::SkipEmptyParts);
    QList<InstalledEntry> result;
    QSet<QString> seen; // The user's own file for an app hides the system's.
    const QStringList usual =
        QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString& folder : appFolders()) {
        // Not deep in a folder the user added, which may be large.
        QDirIterator files(folder, {u"*.desktop"_s}, QDir::Files,
                           usual.contains(folder) ? QDirIterator::Subdirectories
                                                  : QDirIterator::NoIteratorFlags);
        while (files.hasNext()) {
            const QString path = files.next();
            const QString id = QDir(folder).relativeFilePath(path).replace(u'/', u'-');
            QFile file(path);
            if (seen.contains(id) || file.size() > kMaxDesktopFile ||
                !file.open(QIODevice::ReadOnly)) {
                continue;
            }
            seen.insert(id);
            const auto entry = core::parseDesktopEntry(path, file.readAll(), languages, desktops);
            if (entry && (entry->tryExec.isEmpty() ||
                          !QStandardPaths::findExecutable(entry->tryExec).isEmpty())) {
                result.append({.id = id, .entry = *entry});
            }
        }
    }
    return result;
}

QList<PaletteItem> openWith(const QUrl& target) {
    QStringList types{u"x-scheme-handler/"_s + target.scheme()};
    if (target.isLocalFile()) {
        const QMimeType type = QMimeDatabase().mimeTypeForFile(target.toLocalFile());
        types = QStringList{type.name()} + type.aliases() + type.allAncestors();
    }
    QList<PaletteItem> result;
    const auto add = [&](const core::DesktopEntry& entry) {
        if (std::ranges::find(result, entry.name, &PaletteItem::title) != result.end()) {
            return;
        }
        result.append(item({}, entry.name, u"app:"_s + entry.icon,
                           {{.title = tr("Open"), .icon = u"play"_s, .run = [entry, target] {
                                 const QStringList command =
                                     core::execArguments(entry, entry.exec, target);
                                 return entry.terminal ? launch::inTerminal(command, false)
                                                       : launch::start(command);
                             }}}));
    };
    const QList<InstalledEntry> all = desktopEntries();
    // The closest type first: an app for Python files before one for any text.
    for (const QString& type : std::as_const(types)) {
        for (const InstalledEntry& candidate : all) {
            if (candidate.entry.mimeTypes.contains(type)) {
                add(candidate.entry);
            }
        }
    }
    // Then every other app that takes files: some, such as code editors, open more than they say.
    static const QRegularExpression takesFiles(u"%[fFuU]"_s);
    for (const InstalledEntry& candidate : all) {
        if (target.isLocalFile() && !candidate.entry.noDisplay &&
            candidate.entry.exec.contains(takesFiles)) {
            add(candidate.entry);
        }
    }
    if (result.isEmpty()) {
        result.append(item({}, tr("No app opens this."), u"icon:info"_s, {}));
    }
    return result;
}

namespace {

core::DesktopEntry entryOfItem(const QString& itemId) {
    const QList<InstalledEntry> all = desktopEntries();
    for (const InstalledEntry& candidate : all) {
        if (u"app:"_s + candidate.id == itemId) {
            return candidate.entry;
        }
    }
    return {};
}

} // namespace

QStringList appCommand(const QString& itemId) {
    const core::DesktopEntry entry = entryOfItem(itemId);
    return core::execArguments(entry, entry.exec);
}

QStringList uninstallCommand(const QString& itemId) {
    const QString path = QFileInfo(entryOfItem(itemId).path).canonicalFilePath();
    if (path.startsWith(u"/var/lib/snapd/")) {
        const QString name = QFileInfo(path).fileName().section(u'_', 0, 0);
        return {u"sudo"_s, u"snap"_s, u"remove"_s, name};
    }
    bool ok = false;
    const QString owner = path.startsWith(u"/usr/")
                              ? launch::output({u"dpkg-query"_s, u"--search"_s, path}, ok)
                              : QString();
    const QString package = owner.section(u':', 0, 0);
    static const QRegularExpression name(u"^[a-z0-9][a-z0-9+.-]+$"_s);
    return ok && name.match(package).hasMatch()
               ? QStringList{u"sudo"_s, u"apt"_s, u"remove"_s, package}
               : QStringList();
}

Apps installedApps() {
    Apps result;
    const QList<InstalledEntry> all = desktopEntries();
    for (const InstalledEntry& installed : all) {
        if (isOwnApp(installed.id) && installed.entry.exec.contains(u" --run ")) {
            continue; // Daylayer's own tools are here as commands already.
        }
        PaletteItem app = appItem(installed.id, installed.entry);
        if (!installed.entry.noDisplay) {
            result.apps.append(app);
        } else if (installed.entry.exec.startsWith(u"gnome-control-center ")) {
            app.kind = tr("Settings");
            app.keywords << u"settings"_s;
            result.settings.append(app);
        }
    }
    for (const QString& folder : preferences::foldersIn(preferences::appsAlsoIn())) {
        const QFileInfoList images = QDir(folder).entryInfoList({u"*.AppImage"_s}, QDir::Files);
        for (const QFileInfo& image : images) {
            result.apps.append(appImageItem(image));
        }
    }
    std::ranges::sort(result.apps, [](const PaletteItem& a, const PaletteItem& b) {
        return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
    });
    return result;
}

} // namespace daylayer::app::sources
