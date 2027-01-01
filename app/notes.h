// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/notes/note_kind.h"
#include "core/notes/note_store.h"
#include "core/notes/note_tabs.h"
#include "core/notes/note_text.h"
#include "core/notes/text_file.h"
#include "note_view.h"

#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <functional>
#include <optional>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

class Companion;

// Notes (NOT-050 to NOT-067, NOT-090 to NOT-119): one window with tabs, a small one over the others
// or a full one with all pages at its side. A page is a text file in a folder of the user's and is
// saved about a second after typing. A tab can hold any other text file too, which is only written
// when the user says so; until then its changes are in a draft. Files that other programs changed
// are read again.
//
// In several files: notes.cpp has the window and what is open, notes_tabs.cpp the tabs, drafts and
// other files, notes_pages.cpp the pages, their links and types, and notes_content.cpp copying,
// saving copies, pictures and emoji. note_view.h changes and draws the text.
class Notes : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(NotesBackend)
    QML_UNCREATABLE("Created in C++")
    // Goes up when pages came, went or changed.
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(daylayer::app::NoteView* view READ view CONSTANT)
    // The open page's path in the notes folder; empty for a new one that has no text yet, and for
    // other files.
    Q_PROPERTY(QString file READ file NOTIFY changed)
    Q_PROPERTY(QString path READ outsidePath NOTIFY changed) // Of another file.
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString icon READ icon NOTIFY changed)
    // "page", "tasks", "markdown", "plain", "code" or "json".
    Q_PROPERTY(QString kind READ kind NOTIFY changed)
    Q_PROPERTY(QString language READ language NOTIFY changed)
    Q_PROPERTY(QString lineEnds READ lineEnds NOTIFY changed)
    Q_PROPERTY(QString encoding READ encoding NOTIFY changed)
    Q_PROPERTY(QString lastChange READ lastChange NOTIFY changed)
    // How this page is shown: {view, font, small, wide, locked}.
    Q_PROPERTY(QVariantMap look READ look NOTIFY changed)
    Q_PROPERTY(bool locked READ locked NOTIFY changed)
    // Another file has changes that are not in it yet.
    Q_PROPERTY(bool unsaved READ unsaved NOTIFY changed)
    // [{title, icon, unsaved, path}], and which one is open.
    Q_PROPERTY(QVariantList tabs READ tabs NOTIFY changed)
    Q_PROPERTY(int tab READ tab NOTIFY changed)
    // The files on this computer that the page links to, and its pictures that are not shown in the
    // text, as paths; RecentThings knows more about each.
    Q_PROPERTY(QStringList files READ files NOTIFY changed)
    Q_PROPERTY(bool pinned READ pinned NOTIFY changed)
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY changed)
    Q_PROPERTY(bool canGoForward READ canGoForward NOTIFY changed)
    // What went wrong or was done; empty most of the time.
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    // What the user has to answer first: {title, text, input, choices: [{id, title, danger}]}.
    // "input" is there when something can be typed. Empty most of the time.
    Q_PROPERTY(QVariantMap question READ question NOTIFY questionChanged)

public:
    Notes(QQmlEngine& engine, Companion& companion, QObject* parent = nullptr);
    ~Notes() override;
    Q_DISABLE_COPY_MOVE(Notes)

    // "notes.toggle", "notes.new" or "notes.today", from a shortcut or the palette.
    void run(const QString& command, const QString& activationToken);
    // Shows the window with this note.
    void show(const QString& file, const QString& activationToken = {});
    // Shows the window with any text file, such as from `daylayer notes <file>` (NOT-003).
    void showPath(const QString& path, const QString& activationToken);
    // Puts `text` at the end of a note, or in a new one when `file` is empty. A message.
    QString append(const QString& file, const QString& text);
    // Puts a line at the end of the page with this title at the top of the folder, which is made
    // when it is missing. A message.
    QString addLine(const QString& title, const QString& line);
    // The page's text, with what is typed; nothing when it is missing.
    [[nodiscard]] std::optional<QString> textOf(const QString& title);
    // Ticks a task on such a page. A message.
    QString finishTask(const QString& title, const QString& task);
    // Saves what is typed in a note; false when that failed.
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
    // Where `todo ...` and `note ...` go while Notes is on.
    static constexpr QLatin1StringView kTodoPage{"To-do"};
    static constexpr QLatin1StringView kQuickPage{"Quick notes"};

    [[nodiscard]] int revision() const { return m_revision; }
    [[nodiscard]] NoteView* view() { return &m_view; }
    [[nodiscard]] QString file() const { return m_tabs.current().file; }
    [[nodiscard]] QString outsidePath() const { return m_tabs.current().path; }
    [[nodiscard]] QString title() const;
    [[nodiscard]] QString icon() const;
    [[nodiscard]] QString kind() const { return core::noteKindName(m_kind); }
    [[nodiscard]] QString language() const;
    [[nodiscard]] QString lineEnds() const { return core::lineEndName(m_disk.raw); }
    [[nodiscard]] QString encoding() const { return core::encodingName(m_disk.encoding); }
    [[nodiscard]] QString lastChange() const;
    [[nodiscard]] QVariantMap look() const;
    [[nodiscard]] bool locked() const;
    [[nodiscard]] bool unsaved() const { return m_unsaved && !outsidePath().isEmpty(); }
    [[nodiscard]] QVariantList tabs() const;
    [[nodiscard]] int tab() const { return static_cast<int>(m_tabs.at()); }
    [[nodiscard]] QStringList files() const { return m_pageFiles; }
    [[nodiscard]] bool pinned() const;
    [[nodiscard]] bool canGoBack() const { return m_at > (file().isEmpty() ? -1 : 0); }
    [[nodiscard]] bool canGoForward() const { return m_at + 1 < m_visited.size(); }
    [[nodiscard]] QString message() const { return m_message; }
    [[nodiscard]] QVariantMap question() const { return m_question; }

    // The editor's text changed.
    Q_INVOKABLE void edited();
    Q_INVOKABLE void answer(const QString& id, const QString& input);
    Q_INVOKABLE void hide();
    // Hides the window and shows it again, as GNOME takes its new size and place only then.
    Q_INVOKABLE void showAgain();

    // search() for the list: [{file, title, excerpt, details, pin}].
    Q_INVOKABLE [[nodiscard]] QVariantList find(const QString& query);
    // All pages for the sidebar: [{file, stem, title, icon, depth, hasInside, isOpen, pin}].
    Q_INVOKABLE [[nodiscard]] QVariantList tree();
    // The pinned ones: [{file, title, icon, pin}].
    Q_INVOKABLE [[nodiscard]] QVariantList pinnedPages();
    // Shows or hides the pages inside one.
    Q_INVOKABLE void toggleInside(const QString& stem);
    Q_INVOKABLE void open(const QString& file, bool newTab = false);
    Q_INVOKABLE void openPinned(int number);
    // A new page of a type: "page", "tasks", "markdown", "plain", "json", "code-<ending>",
    // "template-<id>" or "note-<file>" for a page of the "Templates" folder; inside the page
    // `stem`, or at the top.
    Q_INVOKABLE void create(const QString& type = QStringLiteral("page"), const QString& stem = {});
    // The types for a menu: [{id, title, section, icon, details}].
    Q_INVOKABLE [[nodiscard]] QVariantList types();
    // The open page as another type (NOT-091), of those ids but templates.
    Q_INVOKABLE void turnInto(const QString& type);
    // A page inside the open one, whose link is at the cursor.
    Q_INVOKABLE void createInside();
    Q_INVOKABLE void openToday();
    Q_INVOKABLE void back() { step(-1); }
    Q_INVOKABLE void forward() { step(1); }
    Q_INVOKABLE void togglePin(const QString& file);
    Q_INVOKABLE void setLook(const QString& key, const QVariant& value);
    // The open page's title as typed in the head; and the emoji before it, empty for none.
    Q_INVOKABLE void rename(const QString& page, const QString& title);
    Q_INVOKABLE void askRename(const QString& page);
    Q_INVOKABLE void setIcon(const QString& icon);
    // Into the page or folder `stem`, or to the top when it is empty (NOT-020).
    Q_INVOKABLE void movePage(const QString& page, const QString& stem);
    // Moves a page with those inside it to the desktop's trash, where it can be restored. The first
    // one asks when there are pages inside.
    Q_INVOKABLE void askRemove(const QString& page);
    Q_INVOKABLE void remove(const QString& page);
    // deleted() for the list: [{title, details}], and putting one back by its place there.
    Q_INVOKABLE [[nodiscard]] QVariantList deletedPages();
    Q_INVOKABLE void putBack(int index);
    // Pages for what is typed after "[[": [{name, title}].
    Q_INVOKABLE [[nodiscard]] QVariantList pagesFor(const QString& word);
    // The pages with a link to the open one: [{file, title}].
    Q_INVOKABLE [[nodiscard]] QVariantList linkedFrom();
    // Opens the link at `position`: a web or mail address, or a page, which is made when there is
    // none.
    Q_INVOKABLE void openLink(int position);
    // Asks when to remind of the line at `position`.
    Q_INVOKABLE void remind(int position);

    Q_INVOKABLE void chooseTab(int index);
    // Saves or asks first.
    Q_INVOKABLE void closeTab(int index);
    Q_INVOKABLE void moveTab(int from, int to);
    Q_INVOKABLE void reopenTab();
    Q_INVOKABLE void openOther();
    Q_INVOKABLE void openPath(const QString& path);
    Q_INVOKABLE void save();
    Q_INVOKABLE void saveAs();
    // Text files dropped on the window; false when none of `urls` is a file, or all are pictures.
    Q_INVOKABLE bool openDropped(const QList<QUrl>& urls);

    // "![name](address)", or without the sign for what is no picture.
    [[nodiscard]] static QString fileLink(const QUrl& file, bool picture);
    // `format` is "md", "html" or "txt".
    Q_INVOKABLE void copyAs(const QString& format);
    // Copies the slide at `position` (core::noteSlide()) as a picture on white.
    Q_INVOKABLE void copySlide(int position);
    // Writes the note to a new file in Downloads.
    Q_INVOKABLE void exportAs(const QString& format);
    // The page as it reads, for the preview. It loads nothing.
    Q_INVOKABLE [[nodiscard]] QString preview(const QColor& link) const;
    // Opens a web or mail link of the preview.
    Q_INVOKABLE void openAddress(const QString& address);
    // Lets the user choose a picture; insertWanted() follows.
    Q_INVOKABLE void choosePicture();
    // Puts the copied picture, or copied picture files, into the note; false when there are none,
    // so that text is pasted as always. A picture without a file is saved in "pictures" beside the
    // notes (NOT-070).
    Q_INVOKABLE bool pastePicture();
    // Links pictures, videos, sounds, PDFs and video projects of this computer; false when none of
    // `urls` is one.
    Q_INVOKABLE bool addFiles(const QList<QUrl>& urls);
    // The first time a text speaks of, such as "Saturday at 8:00"; or empty.
    Q_INVOKABLE [[nodiscard]] static QString timeIn(const QString& text);
    Q_INVOKABLE void showInFolder();

    // Goes to the folder in the settings, if it is another one now.
    void useFolder();

signals:
    void changed();
    void fileMoved(const QString& from, const QString& to);
    void messageChanged();
    void questionChanged();
    // Show `text` in the editor, with the cursor there, or where it is when that is -1.
    void loaded(const QString& text, int cursor);
    void insertWanted(const QString& text);
    void reminderWanted(const QString& text, const QDateTime& when);

private:
    // Writes `text` over `old` in a page, and shows it if it is open. A message.
    QString replaceText(const QString& file, const QString& old, const QString& text);

    static constexpr QLatin1StringView kPinsKey{"notes/pinned"};

    struct Choice {
        QString id;
        QString title;
        bool danger = false;
    };
    using Answer = std::function<void(const QString& id, const QString& input)>;

    bool createWindow();
    void raise(const QString& activationToken);
    void load(int cursor = -1);
    void readCurrent(int cursor);
    void showText(const QString& text, int cursor);
    void useKind();
    void step(int by);
    void visit(const QString& file);
    bool leave();
    void remember();
    void describe();
    void watch();
    void filesChanged();
    void outsideChanged();
    void touch();
    [[nodiscard]] const QList<core::Note>& notes();
    void setMessage(const QString& message, bool stays = false);
    void ask(const QString& title, const QString& text, const QList<Choice>& choices,
             const Answer& answer, const std::optional<QString>& input = std::nullopt);
    void dropQuestion();

    // notes_tabs.cpp
    [[nodiscard]] static QString fileHash(const QString& path);
    [[nodiscard]] static QString draftPath(const QString& draft);
    bool keepDraft();
    void dropDraft();
    void writeOutside(core::TextEncoding encoding);
    bool autoSave();
    void closeNow(int index);
    void afterTabs();

    // notes_pages.cpp
    void openNew(const core::NoteTab& tab, const QString& text);
    void retype(const QString& ending);
    [[nodiscard]] static QString templateText(const QString& id);
    void follow(const QString& page, const QString& now, const QList<core::Note>& before,
                bool links = true);
    void relink(const QMap<QString, QString>& moved, const QList<core::Note>& before);
    void renameNow(const QString& page, const QString& title, bool links);
    void movedFile(const QString& from, const QString& to);
    void setLookOf(const QString& file, const QString& key, const QVariant& value);
    [[nodiscard]] QString contentAs(const QString& format) const;

    QQmlEngine& m_engine;
    Companion& m_companion;
    core::NoteStore m_store;
    core::NoteTabs m_tabs;
    NoteView m_view;
    QPointer<QQuickWindow> m_window;
    QFileSystemWatcher m_watcher;
    QTimer m_save;
    QTimer m_settle; // After the watcher: programs write a file in several steps.
    QTimer m_messageEnd;
    QString m_text;        // As it is in the editor.
    QString m_base;        // As it is in the file, as far as Daylayer knows.
    core::TextFile m_disk; // The file with its line ends and encoding.
    QString m_refused;     // The state of a changed file that the user kept the own text over.
    QStringList m_visited;
    qsizetype m_at = -1; // In m_visited.
    QStringList m_pins;
    QStringList m_open;        // Pages in the sidebar that show those inside.
    QVariantMap m_looks;       // By file or path; see look().
    QList<core::Note> m_notes; // For m_notesOf.
    int m_notesOf = -1;        // The revision they were read for.
    QList<core::NoteStore::Deleted> m_deleted;
    QStringList m_pageFiles;
    QString m_message;
    QVariantMap m_question;
    Answer m_answer;
    core::NoteKind m_kind = core::NoteKind::Page;
    int m_revision = 0;
    bool m_unsaved = false;
    bool m_loading = false;
    bool m_loaded = false;  // A tab's text is in the editor.
    bool m_inexact = false; // The editor cannot hold the text as it is, so it must not write it.
    bool m_raise = false;   // Keep the window over the others once it has the keyboard.
};

} // namespace daylayer::app
