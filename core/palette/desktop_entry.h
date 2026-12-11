// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <optional>

namespace daylayer::core {

// An application's .desktop file (freedesktop.org Desktop Entry Specification).
struct DesktopEntry {
    struct Action {
        QString name;
        QString exec;
    };

    QString path;
    QString name;
    QString genericName;
    QStringList keywords;
    QString icon;
    QStringList categories;
    QStringList mimeTypes; // Of the files it opens; "x-scheme-handler/https" for links.
    QString exec;
    QString workingDirectory;
    QString tryExec; // A program that must exist for the entry to be shown, or empty.
    bool terminal = false;
    bool noDisplay = false; // Not in menus; the panels of GNOME Settings are such entries.
    QList<Action> actions;  // "New Window" and the like.
};

// Reads a .desktop file's contents. `languages` are tried in order for names ("de_AT", "de").
// Empty for anything that is not an application for one of `desktops`, such as "GNOME".
[[nodiscard]] std::optional<DesktopEntry> parseDesktopEntry(const QString& path,
                                                            const QByteArray& contents,
                                                            const QStringList& languages,
                                                            const QStringList& desktops);

// The program and arguments of an Exec line of `entry`, to open `target` (a URL) or nothing.
// Nothing goes through a shell. Empty when the line is malformed.
[[nodiscard]] QStringList execArguments(const DesktopEntry& entry, const QString& exec,
                                        const QUrl& target = {});

} // namespace daylayer::core
