// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "note_store.h"

#include <QList>
#include <QMap>
#include <QSet>
#include <QString>

// Notes as pages (NOT-020, NOT-024): a page inside "Trip.md" is a file in the folder "Trip" beside
// it, and "[[Packing]]" in a text is a link to a page. Files are paths in the notes folder.
namespace daylayer::core {

// "Trip/Packing" for "Trip/Packing.md". Other files, which have no pages inside, and folders keep
// their whole name.
[[nodiscard]] QString pageStem(const QString& file);
// Without the ending that makes it a note: "Trip/data" for "Trip/data.json".
[[nodiscard]] QString fileBase(const QString& file);
// The folder a file is in, empty for the notes folder itself.
[[nodiscard]] QString pageFolder(const QString& file);
// A title as a file name, without the ending; empty when nothing of it can be used.
[[nodiscard]] QString pageFileName(const QString& title);

struct NotePage {
    QString file;  // Empty for a folder without a page of its own.
    QString stem;  // See pageStem(). Also the folder of the pages inside.
    QString title; // Without the icon.
    QString icon;
    int depth = 0;
    bool hasInside = false;
    bool isOpen = false;
};
// All pages as a tree, each before those inside it, by title. The pages inside show for stems in
// `open` only.
[[nodiscard]] QList<NotePage> pageTree(const QList<Note>& notes, const QSet<QString>& open);

struct PageLink {
    qsizetype start = 0; // Of the page's name in the text.
    qsizetype length = 0;
    QString page;
};
// The links of a text, but for those in code.
[[nodiscard]] QList<PageLink> pageLinks(const QString& text);
// The note that a link means: by its path, then by its file's name, then by its title. Empty when
// there is none.
[[nodiscard]] QString findPage(const QString& page, const QList<Note>& notes);
// What a link to the note says: its file's name, or its path when other notes have that name.
[[nodiscard]] QString pageName(const QString& file, const QList<Note>& notes);
// The notes with a link to `file`, but itself.
[[nodiscard]] QList<Note> linkedFrom(const QString& file, const QList<Note>& notes);

// `text` with its links changed so that they mean the same notes after files were renamed: `moved`
// has the new file for the old one, and `before` and `after` are all notes at both times.
[[nodiscard]] QString relinked(const QString& text, const QMap<QString, QString>& moved,
                               const QList<Note>& before, const QList<Note>& after);

} // namespace daylayer::core
