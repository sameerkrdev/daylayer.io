// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

// The open tabs of the notes window (NOT-004), as they come back after a restart. They hold where
// texts are, never a text.
namespace daylayer::core {

struct NoteTab {
    QString file;   // A note, in the notes folder; empty for a new one and for other files.
    QString folder; // Of a new note: where in the notes folder it goes.
    QString ending = QStringLiteral("md"); // Of a new note: "md", or that of another type.
    QString view;                          // Of a new note; see noteKind().
    QString path;                          // Another text file; empty for a note.
    QString draft; // The name of the file with its changes that are not saved; usually empty.
    QString hash;  // Of what was in the file when the draft was begun.
    int cursor = 0;
    QList<int> folds; // Folded lines, from 0.

    [[nodiscard]] bool isNew() const { return file.isEmpty() && path.isEmpty(); }
    bool operator==(const NoteTab&) const = default;
};

// There is always one tab at least.
class NoteTabs {
public:
    [[nodiscard]] const QList<NoteTab>& all() const { return m_all; }
    [[nodiscard]] qsizetype at() const { return m_at; }
    [[nodiscard]] const NoteTab& current() const { return m_all.at(m_at); }
    [[nodiscard]] NoteTab& current() { return m_all[m_at]; }
    // The tab with this note or file, or -1.
    [[nodiscard]] qsizetype find(const NoteTab& tab) const;

    void choose(qsizetype at);
    // Beside the current one, which it becomes.
    void add(const NoteTab& tab);
    void close(qsizetype at);
    void move(qsizetype from, qsizetype to);
    // Opens the tab closed last again; false when there is none.
    bool reopen();
    // A note has another name now.
    void renamed(const QString& from, const QString& to);

    // For the settings.
    [[nodiscard]] QByteArray toJson() const;
    [[nodiscard]] static NoteTabs fromJson(const QByteArray& json);

private:
    QList<NoteTab> m_all{NoteTab()};
    QList<NoteTab> m_closed;
    qsizetype m_at = 0;
};

// Whether `name` is one that newDraftName() makes, and no path.
[[nodiscard]] bool isDraftName(const QString& name);
[[nodiscard]] QString newDraftName();

} // namespace daylayer::core
