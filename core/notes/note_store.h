// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>

#include <optional>

namespace daylayer::core {

// A note is a text file; `file` is its path in the notes folder, such as "Trip/Packing.md".
struct Note {
    QString file;
    QString title;
    QString text;
    QDateTime modified;
};

// The folder with the notes and those in folders of it (NOT-051, NOT-020). Files stay ordinary
// files that other programs may change at any time, so a save looks first, and never writes over a
// text that Daylayer has not read. Texts have "\n" at each line's end; the file keeps its own
// (NOT-100).
class NoteStore {
public:
    [[nodiscard]] const QString& folder() const { return m_folder; }
    void setFolder(const QString& folder);
    // Empty for a path that leads out of the notes folder, also through a link.
    [[nodiscard]] QString path(const QString& file) const;

    // Every note, last changed first. Only files that changed since the last time are read.
    [[nodiscard]] QList<Note> notes();
    // Nothing when the file is gone, is no text or is too large.
    [[nodiscard]] std::optional<QString> read(const QString& file) const;

    struct Saved {
        QString file;     // Its name, new for a new note.
        QString conflict; // The file that keeps what another program had written; usually empty.
        bool ok = false;
        bool tooLarge = false; // Nothing was written: it could not be read again.
    };
    // Writes a note. `base` is its text as it was last read or saved; when the file says something
    // else by now, that is copied to a file of its own first. An empty `file` is a new note in
    // `folder`, with this ending.
    [[nodiscard]] Saved save(const QString& file, const QString& text, const QString& base,
                             const QString& folder = {},
                             const QString& ending = QStringLiteral("md")) const;
    // Names a note that Daylayer named itself, by its date or as a new page, after its title. The
    // name it has now.
    [[nodiscard]] QString settleName(const QString& file, const QString& title) const;

    // These take a page, or a folder that has none, together with the pages inside (NOT-020).
    // The page's new path, with a number when the name is taken; empty when that failed.
    [[nodiscard]] QString rename(const QString& page, const QString& title) const;
    // Into `folder`, or to the top when it is empty.
    [[nodiscard]] QString move(const QString& page, const QString& folder) const;
    [[nodiscard]] bool moveToTrash(const QString& page) const;
    // A new page with this title in `folder`; empty when that failed.
    [[nodiscard]] QString add(const QString& title, const QString& text, const QString& folder,
                              const QString& ending = QStringLiteral("md")) const;
    // The same text as a file of another type, such as "json" (NOT-091). Its new path; empty when
    // that failed. Pages inside stay in their folder.
    [[nodiscard]] QString retype(const QString& file, const QString& ending) const;

    // A note of this folder in the desktop's trash.
    struct Deleted {
        QString trashed; // Its name in the trash; empty for a folder alone.
        QString inside;  // That of the folder with the pages inside it; usually empty.
        QString file;    // As it was called.
        QString title;
        QString text;
        QDateTime when;
    };
    // The newest first. shortcut: only the trash of the home folder; look in ".Trash-<uid>" of
    // other drives when people keep their notes there.
    [[nodiscard]] QList<Deleted> deleted() const;
    // Puts it back with the pages inside, under a free name when its own is taken by now. Its name,
    // or empty when that failed.
    [[nodiscard]] QString restore(const Deleted& note) const;

private:
    [[nodiscard]] bool isFile(const QString& page) const;
    [[nodiscard]] QString freeName(const QString& base, const QString& ending,
                                   bool alsoFolder = false) const;
    [[nodiscard]] QString relocate(const QString& page, const QString& to) const;
    [[nodiscard]] bool hasPagesInside(const QString& stem) const;
    [[nodiscard]] QString trashedPath(const QString& original) const;

    struct Cached {
        Note note;
        qint64 size = 0;
    };
    QString m_folder;
    QHash<QString, Cached> m_read; // By file.
};

} // namespace daylayer::core
