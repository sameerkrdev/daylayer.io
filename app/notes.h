// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/notes/note_store.h"
#include "core/notes/note_text.h"

#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QQuickTextDocument>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQmlIntegration>

class QQmlEngine;
class QQuickWindow;
class QTextDocument;

namespace daylayer::app {

class Companion;
class NoteHighlighter;

// Notes (NOT-050 to NOT-067): one small window over the others, with many notes, each a Markdown
// file in a folder of the user's. It saves by itself about a second after typing, and reads files
// again that other programs changed.
class Notes : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(NotesBackend)
    QML_UNCREATABLE("Created in C++")
    // Goes up when notes came, went or changed.
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    // The open note's file name; empty for a new one that has no text yet.
    Q_PROPERTY(QString file READ file NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(int words READ words NOTIFY changed)
    Q_PROPERTY(int characters READ characters NOTIFY changed)
    // The note's pictures that are on this computer, as file URLs.
    Q_PROPERTY(QList<QUrl> images READ images NOTIFY changed)
    Q_PROPERTY(bool pinned READ pinned NOTIFY changed)
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY changed)
    Q_PROPERTY(bool canGoForward READ canGoForward NOTIFY changed)
    // What went wrong or was done; empty most of the time.
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)

public:
    Notes(QQmlEngine& engine, Companion& companion, QObject* parent = nullptr);
    ~Notes() override;
    Q_DISABLE_COPY_MOVE(Notes)

    // "notes.toggle", "notes.new" or "notes.today", from a shortcut or the palette.
    void run(const QString& command, const QString& activationToken);
    // Shows the window with this note.
    void show(const QString& file, const QString& activationToken = {});
    // Puts `text` at the end of a note, or in a new one when `file` is empty. A message.
    QString append(const QString& file, const QString& text);
    // Saves what is typed; false when that failed.
    bool flush();
    // Today's note; made when there is none yet. Empty when that failed.
    [[nodiscard]] QString today();

    struct Found {
        core::Note note;
        QString excerpt;
        int pin = 0; // 1 to 9, or 0.
    };
    // Notes with every word of `query` in their text or file name: pinned ones first, then those
    // with the words in the title, then the last changed.
    [[nodiscard]] QList<Found> search(const QString& query);
    // Notes that Daylayer or another program moved to the trash, and putting one back; a message
    // (NOT-073).
    [[nodiscard]] QList<core::NoteStore::Deleted> deleted();
    QString restore(const core::NoteStore::Deleted& note);
    [[nodiscard]] QString path(const QString& file) const { return m_store.path(file); }

    [[nodiscard]] int revision() const { return m_revision; }
    [[nodiscard]] QString file() const { return m_file; }
    [[nodiscard]] QString title() const;
    [[nodiscard]] int words() const { return m_words; }
    [[nodiscard]] int characters() const { return m_characters; }
    [[nodiscard]] QList<QUrl> images() const { return m_images; }
    [[nodiscard]] bool pinned() const;
    [[nodiscard]] bool canGoBack() const { return m_at > (m_file.isEmpty() ? -1 : 0); }
    [[nodiscard]] bool canGoForward() const { return m_at + 1 < m_visited.size(); }
    [[nodiscard]] QString message() const { return m_message; }

    // The editor's document, once.
    Q_INVOKABLE void attach(QQuickTextDocument* document);
    Q_INVOKABLE void setStyle(const QColor& faint, const QColor& accent, const QColor& fill,
                              qreal size);
    // The editor's text changed.
    Q_INVOKABLE void edited();
    // search() for the list: [{file, title, excerpt, details, pin}].
    Q_INVOKABLE [[nodiscard]] QVariantList find(const QString& query);
    Q_INVOKABLE void open(const QString& file);
    Q_INVOKABLE void openPinned(int number);
    Q_INVOKABLE void create();
    Q_INVOKABLE void openToday();
    Q_INVOKABLE void back() { step(-1); }
    Q_INVOKABLE void forward() { step(1); }
    Q_INVOKABLE void togglePin(const QString& file);
    // Moves a note to the desktop's trash, where it can be restored.
    Q_INVOKABLE void remove(const QString& file);
    // Changes the text as core::formatNote() says, or "enter" as continueNote(). What to select
    // then; (-1, -1) when nothing changed.
    Q_INVOKABLE QPoint format(const QString& what, int start, int end);
    // `format` is "md", "html" or "txt".
    Q_INVOKABLE void copyAs(const QString& format);
    // Copies the slide at `position` (core::noteSlide()) as a picture on white.
    Q_INVOKABLE void copySlide(int position);
    // Writes the note to a new file in Downloads.
    Q_INVOKABLE void exportAs(const QString& format);
    // Lets the user choose a picture; insertWanted() follows.
    Q_INVOKABLE void choosePicture();
    // Puts the copied picture, or copied picture files, into the note; false when there are none,
    // so that text is pasted as always. A picture without a file is saved in "pictures" beside the
    // notes (NOT-070).
    Q_INVOKABLE bool pastePicture();
    // Links picture files of this computer; false when none of `urls` is one.
    Q_INVOKABLE bool addPictures(const QList<QUrl>& urls);
    // Where the list item at `position` starts, or -1; and moves it before the line at `to`.
    Q_INVOKABLE [[nodiscard]] int listItemAt(int position) const;
    Q_INVOKABLE QPoint moveItem(int from, int to);
    // Emoji for a word after ":", as [{text, name}] (NOT-072).
    Q_INVOKABLE [[nodiscard]] QVariantList emoji(const QString& word);
    // Opens the web or mail address at `position`, if there is one.
    Q_INVOKABLE void openLink(int position);
    Q_INVOKABLE void openFile(const QUrl& url);
    Q_INVOKABLE void showInFolder();
    Q_INVOKABLE void hide();

signals:
    void changed();
    void messageChanged();
    // Show `text` in the editor, with the cursor at its end, or where it is when `keepCursor`.
    void loaded(const QString& text, bool keepCursor);
    void insertWanted(const QString& text);

private:
    bool createWindow();
    void useFolder();
    void load(const QString& file, const QString& text, bool keepCursor = false);
    void step(int by);
    void visit(const QString& file);
    void leave();
    void describe();
    void watch();
    void filesChanged();
    void renamed(const QString& from, const QString& to);
    void setMessage(const QString& message, bool stays = false);
    QPoint apply(const std::optional<core::NoteEdit>& edit);
    [[nodiscard]] QString contentAs(const QString& format) const;

    QQmlEngine& m_engine;
    Companion& m_companion;
    core::NoteStore m_store;
    QPointer<QQuickWindow> m_window;
    QPointer<QTextDocument> m_document;
    QPointer<NoteHighlighter> m_highlighter; // The document owns it.
    QFileSystemWatcher m_watcher;
    QTimer m_save;
    QTimer m_settle; // After the watcher: programs write a file in several steps.
    QTimer m_messageEnd;
    QString m_file;
    QString m_text; // As it is in the editor.
    QString m_base; // As it is in the file, as far as Daylayer knows.
    QStringList m_visited;
    qsizetype m_at = -1; // In m_visited.
    QStringList m_pins;
    QList<QUrl> m_images;
    QStringList m_emoji; // Lines of emoji.tsv, once one is asked for.
    QString m_message;
    int m_words = 0;
    int m_characters = 0;
    int m_revision = 0;
    bool m_unsaved = false;
    bool m_loading = false;
    bool m_raise = false; // Keep the window over the others once it has the keyboard.
};

} // namespace daylayer::app
