// SPDX-License-Identifier: GPL-3.0-or-later
#include "launch.h"
#include "media/media.h"
#include "preferences.h"
#include "sources.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QMimeData>
#include <QMimeDatabase>
#include <QProcess>
#include <QUrl>

#include <algorithm>
#include <memory>
#include <utility>

namespace daylayer::app::sources {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxListed = 100;

QString homeShortened(const QString& path) {
    const QString home = QDir::homePath();
    return path == home || path.startsWith(home + u'/') ? u'~' + path.sliced(home.size()) : path;
}

QString copyFile(const QString& path) {
    auto data = std::make_unique<QMimeData>();
    data->setUrls({QUrl::fromLocalFile(path)});
    QGuiApplication::clipboard()->setMimeData(data.release()); // The clipboard owns it.
    return {};
}

} // namespace

PaletteItem file(const QString& path, bool folder) {
    const QFileInfo info(path);
    const QString parent = info.path();
    const QString inside = folder ? path : parent;
    QList<PaletteAction> actions;
    actions.append({.title = tr("Open"), .icon = u"play"_s, .run = [path] {
                        return launch::open(QUrl::fromLocalFile(path));
                    }});
    actions.append({.title = tr("Show in the folder"),
                    .icon = u"folder"_s,
                    .run = [path] { return launch::showInFolder(path); },
                    .keys = u"Ctrl+Shift+O"_s});
    actions.append(copyAction(tr("Copy the path"), path));
    actions.append({.title = tr("Copy the file"), .icon = u"duplicate"_s, .run = [path] {
                        return copyFile(path);
                    }});
    actions.append({.title = tr("Open a terminal here"),
                    .icon = u"keyboard"_s,
                    .run =
                        [inside] {
                            // Without a command, the terminal starts the user's shell.
                            return launch::inTerminal({}, false, inside);
                        },
                    .keys = u"Ctrl+Alt+Return"_s});
    addUseIn(actions, folder ? u"folder"_s : Media::kindOf(path), path);
    actions.append({.title = tr("Move to the trash"),
                    .icon = u"trash"_s,
                    .run =
                        [path] {
                            return QFile::moveToTrash(path) ? QString()
                                                            : tr("Could not move it to the trash.");
                        },
                    .after = PaletteAction::After::Delete,
                    .keys = u"Ctrl+X"_s});
    static const QMimeDatabase types;
    QString icon = u"folder"_s;
    if (!folder) {
        const QMimeType type = types.mimeTypeForFile(path, QMimeDatabase::MatchExtension);
        icon = QIcon::hasThemeIcon(type.iconName()) ? type.iconName() : type.genericIconName();
    }
    PaletteItem result = item({}, info.fileName(), u"app:"_s + icon, actions);
    result.subtitle = homeShortened(parent);
    result.file = path;
    result.kind = folder ? tr("Folder") : tr("File");
    return result;
}

QList<PaletteItem> filesAt(const QString& typed, bool hidden) {
    const QString path = typed.startsWith(u'~') ? QDir::homePath() + typed.sliced(1) : typed;
    const qsizetype slash = path.lastIndexOf(u'/');
    const QString folder = path.first(slash + 1);
    const QString start = path.sliced(slash + 1);
    QList<PaletteItem> result;
    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot;
    if (hidden || start.startsWith(u'.')) {
        filters |= QDir::Hidden;
    }
    // QDir::Time puts the newest first.
    const QDir::SortFlags order = preferences::filesSort() == u"modified"
                                      ? QDir::DirsFirst | QDir::Time
                                      : QDir::DirsFirst | QDir::Name | QDir::IgnoreCase;
    QFileInfoList entries = QDir(folder).entryInfoList(filters, order);
    if (preferences::filesSort() == u"created") {
        // Not every file system knows it: those files come last, by name.
        std::ranges::stable_sort(entries, std::ranges::greater(), [](const QFileInfo& entry) {
            return std::pair(entry.isDir(), entry.birthTime());
        });
    }
    for (const QFileInfo& entry : entries) {
        if (result.size() < kMaxListed && entry.fileName().startsWith(start, Qt::CaseInsensitive)) {
            result.append(file(entry.filePath(), entry.isDir()));
        }
    }
    return result;
}

QList<PaletteItem> terminalCommand(const QString& typed) {
    const QStringList command = QProcess::splitCommand(typed);
    if (command.isEmpty()) {
        const PaletteItem hint =
            item({}, tr("Type a command, such as ping daylayer.io"), u"icon:keyboard"_s, {});
        return {hint};
    }
    QList<PaletteAction> actions;
    actions.append({.title = tr("Run in a terminal"), .icon = u"keyboard"_s, .run = [command] {
                        return launch::inTerminal(command, true);
                    }});
    actions.append({.title = tr("Run and show the output"),
                    .icon = u"play"_s,
                    .run =
                        [command] {
                            bool ok = false;
                            return launch::output(command, ok);
                        },
                    .after = PaletteAction::After::Stay});
    actions.append(
        {.title = tr("Run and copy the output"), .icon = u"clipboard"_s, .run = [command] {
             bool ok = false;
             const QString text = launch::output(command, ok);
             if (ok) {
                 launch::copy(text);
             }
             return ok ? QString() : text;
         }});
    PaletteItem result = item({}, typed.trimmed(), u"icon:keyboard"_s, actions);
    // The preview: what is run, with what.
    result.subtitle = tr("Runs %1 with these arguments: %2. | * and $ mean nothing.")
                          .arg(command.constFirst(), command.sliced(1).join(u", "));
    if (command.size() == 1) {
        result.subtitle = tr("Runs %1").arg(command.constFirst());
    }
    return {result};
}

} // namespace daylayer::app::sources
