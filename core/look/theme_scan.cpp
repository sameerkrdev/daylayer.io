// SPDX-License-Identifier: GPL-3.0-or-later
#include "theme_scan.h"

#include <QDir>
#include <QFile>
#include <QHash>

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kLargestIndex = 1'000'000;
constexpr int kDeepest = 4; // Themes that a theme takes missing icons from.

// The "[Icon Theme]" part of an index.theme and each folder's size.
struct ThemeIndex {
    QStringList folders;
    QStringList parents;
    QHash<QString, int> sizes;
    bool hidden = false;
};

ThemeIndex readIndex(const QString& path) {
    QFile file(path);
    ThemeIndex index;
    if (!file.open(QIODevice::ReadOnly)) {
        return index;
    }
    QString group;
    const QStringList lines = QString::fromUtf8(file.read(kLargestIndex)).split(u'\n');
    for (const QString& raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(u'[') && line.endsWith(u']')) {
            group = line.sliced(1, line.size() - 2);
            continue;
        }
        const QString key = line.section(u'=', 0, 0).trimmed();
        const QString value = line.section(u'=', 1).trimmed();
        if (group != u"Icon Theme") {
            if (key == u"Size") {
                index.sizes.insert(group, value.toInt());
            }
        } else if (key == u"Directories") {
            index.folders = value.split(u',', Qt::SkipEmptyParts);
        } else if (key == u"Inherits") {
            index.parents = value.split(u',', Qt::SkipEmptyParts);
        } else if (key == u"Hidden") {
            index.hidden = value == u"true";
        }
    }
    return index;
}

bool isTheme(ThemeKind kind, const QString& path) {
    switch (kind) {
    case ThemeKind::Gtk:
        return QFile::exists(path + u"/gtk-3.0/gtk.css"_s) ||
               QFile::exists(path + u"/gtk-4.0/gtk.css"_s);
    case ThemeKind::Shell:
        return QFile::exists(path + u"/gnome-shell/gnome-shell.css"_s);
    case ThemeKind::Icons: {
        const ThemeIndex index = readIndex(path + u"/index.theme"_s);
        return !index.folders.isEmpty() && !index.hidden;
    }
    case ThemeKind::Cursors:
        return QDir(path + u"/cursors"_s).exists();
    case ThemeKind::Sounds:
        return QFile::exists(path + u"/index.theme"_s);
    }
    return false;
}

QString iconIn(const QString& path, const ThemeIndex& index, const QString& icon) {
    constexpr int kSize = 48;
    QString best;
    int least = std::numeric_limits<int>::max();
    for (const QString& folder : index.folders) {
        const int apart = std::abs(index.sizes.value(folder, 0) - kSize);
        if (apart >= least || folder.contains(u"symbolic")) {
            continue;
        }
        for (const QString& ending : {u".svg"_s, u".png"_s}) {
            const QString file = path + u'/' + folder + u'/' + icon + ending;
            if (QFile::exists(file)) {
                best = file;
                least = apart;
                break;
            }
        }
    }
    return best;
}

// NOLINTNEXTLINE(misc-no-recursion): at most kDeepest deep.
QString findIcon(const QString& theme, const QString& icon, const QStringList& folders, int depth) {
    if (depth > kDeepest || theme.contains(u'/')) {
        return {};
    }
    QStringList parents;
    for (const QString& folder : folders) {
        const QString path = folder + u'/' + theme;
        const ThemeIndex index = readIndex(path + u"/index.theme"_s);
        const QString found = iconIn(path, index, icon);
        if (!found.isEmpty()) {
            return found;
        }
        parents += index.parents;
    }
    for (const QString& parent : std::as_const(parents)) {
        const QString found = findIcon(parent.trimmed(), icon, folders, depth + 1);
        if (!found.isEmpty()) {
            return found;
        }
    }
    return {};
}

} // namespace

QStringList themeFolders(ThemeKind kind, const QString& home) {
    if (kind == ThemeKind::Gtk || kind == ThemeKind::Shell) {
        return {home + u"/.themes"_s, home + u"/.local/share/themes"_s, u"/usr/share/themes"_s};
    }
    if (kind == ThemeKind::Sounds) {
        return {home + u"/.local/share/sounds"_s, u"/usr/share/sounds"_s};
    }
    return {home + u"/.icons"_s, home + u"/.local/share/icons"_s, u"/usr/share/icons"_s};
}

QStringList themesIn(ThemeKind kind, const QStringList& folders) {
    QStringList result;
    for (const QString& folder : folders) {
        const QStringList names = QDir(folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        std::ranges::copy_if(names, std::back_inserter(result), [&](const QString& name) {
            return !result.contains(name) && name != u"hicolor" && name != u"default" &&
                   isTheme(kind, folder + u'/' + name);
        });
    }
    result.sort(Qt::CaseInsensitive);
    return result;
}

QString shellThemeFile(const QString& name, const QStringList& folders) {
    if (name.isEmpty() || name.contains(u'/') || name.startsWith(u'.')) {
        return {};
    }
    for (const QString& folder : folders) {
        const QString path = folder + u'/' + name;
        if (isTheme(ThemeKind::Shell, path)) {
            return path + u"/gnome-shell/gnome-shell.css"_s;
        }
    }
    return {};
}

QString themeIcon(const QString& theme, const QString& icon, const QStringList& folders) {
    return findIcon(theme, icon, folders, 0);
}

} // namespace daylayer::core
