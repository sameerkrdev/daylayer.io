// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>

#include <optional>

namespace daylayer::core {

// A note is a Markdown file; `file` is its name in the notes folder.
struct Note {
    QString file;
    QString title;
    QString text;
    QDateTime modified;
};

// The folder with the notes (NOT-051). Files stay ordinary files that other programs may change at
// any time, so a save looks first, and never writes over a text that Daylayer has not read.
class NoteStore {
public:
    [[nodiscard]] const QString& folder() const { return m_folder; }
    void setFolder(const QString& folder);
    [[nodiscard]] QString path(const QString& file) const;

    // Every note, last changed first. Only files that changed since the last time are read.
    [[nodiscard]] QList<Note> notes();
    // Nothing when the file is gone, is not UTF-8 text or is too large.
    [[nodiscard]] std::optional<QString> read(const QString& file) const;

    struct Saved {
        QString file;     // Its name, new for a new note.
        QString conflict; // The file that keeps what another program had written; usually empty.
        bool ok = false;
    };
    // Writes a note. `base` is its text as it was last read or saved; when the file says something
    // else by now, that is copied to a file of its own first. An empty `file` is a new note.
    [[nodiscard]] Saved save(const QString& file, const QString& text, const QString& base) const;
    // Names a note that still has the date it was made on as its name after its title. The name it
    // has now.
    [[nodiscard]] QString settleName(const QString& file, const QString& title) const;
    [[nodiscard]] bool moveToTrash(const QString& file) const;

    // A note of this folder in the desktop's trash.
    struct Deleted {
        QString trashed; // Its name in the trash.
        QString file;    // As it was called.
        QString title;
        QString text;
        QDateTime when;
    };
    // The newest first. shortcut: only the trash of the home folder; look in ".Trash-<uid>" of
    // other drives when people keep their notes there.
    [[nodiscard]] QList<Deleted> deleted() const;
    // Puts it back, under a free name when its own is taken by now. Its name, or empty when that
    // failed.
    [[nodiscard]] QString restore(const Deleted& note) const;

private:
    [[nodiscard]] QString freeName(const QString& base) const;

    struct Cached {
        Note note;
        qint64 size = 0;
    };
    QString m_folder;
    QHash<QString, Cached> m_read; // By file name.
};

} // namespace daylayer::core
