// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/notes/note_find.h"
#include "core/notes/note_kind.h"
#include "core/notes/note_text.h"
#include "note_highlighter.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QQuickTextDocument>
#include <QSize>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QVariantList>
#include <QtQmlIntegration>

#include <optional>

namespace daylayer::app {

// The text in the notes window's editor (NOT-090 to NOT-105): what the keys and menus change in it,
// what is drawn beside it, what is folded away and what is searched. It never saves; see Notes.
class NoteView : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(NoteViewBackend)
    QML_UNCREATABLE("Created in C++")
    // What to draw around the text between the edges of setRange(): [{kind, x, y, width, height,
    // at, on, text}]. "at" is a position in the text. Kinds: bullet, box, rule, quote, note, tip,
    // warning, code, picture, fold, table and number (of a line of code). A table has "columns",
    // the edges of its columns, and "rows", where its rows start; neither when it shows as it is
    // written.
    Q_PROPERTY(QVariantList marks READ marks NOTIFY marksChanged)
    Q_PROPERTY(int line READ line NOTIFY moved) // From 1.
    Q_PROPERTY(int column READ column NOTIFY moved)
    Q_PROPERTY(int chosen READ chosen NOTIFY moved) // Characters in the selection.
    Q_PROPERTY(int words READ words NOTIFY described)
    Q_PROPERTY(int characters READ characters NOTIFY described)
    Q_PROPERTY(int lines READ lines NOTIFY described)
    Q_PROPERTY(int tasks READ tasks NOTIFY described)
    Q_PROPERTY(int tasksDone READ tasksDone NOTIFY described)
    // The first mistake in JSON, and where it is; empty when there is none.
    Q_PROPERTY(QString mistake READ mistake NOTIFY described)
    Q_PROPERTY(int mistakeAt READ mistakeAt NOTIFY described)
    Q_PROPERTY(int finds READ finds NOTIFY findsChanged)
    // "all", "open" or "done" tasks show.
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)

public:
    explicit NoteView(QObject* parent = nullptr);

    [[nodiscard]] QString text() const;
    // How the text is read. `folder` and `root` are where its pictures are.
    void setKind(core::NoteKind kind, const QString& file, const QString& folder,
                 const QString& root);
    void setLocked(bool locked) { m_locked = locked; }
    // The text was changed by typing or a menu, not by opening it.
    void typed();
    [[nodiscard]] int position() const { return m_position; }
    // Whether pictures show in the text.
    [[nodiscard]] bool showsPictures() const;
    [[nodiscard]] QList<int> folds() const;
    void setFolds(const QList<int>& lines);
    // The page that a "[[link]]" at this position names, and the web or mail address there.
    [[nodiscard]] QString pageAt(int position) const;
    [[nodiscard]] QString linkAt(int position) const;
    // Changes the text; what to select then, or (-1, -1) when nothing changed.
    QPoint apply(const std::optional<core::NoteEdit>& edit);

    [[nodiscard]] QVariantList marks() const { return m_marks; }
    [[nodiscard]] int line() const { return m_line; }
    [[nodiscard]] int column() const { return m_column; }
    [[nodiscard]] int chosen() const { return m_chosen; }
    [[nodiscard]] int words() const { return m_words; }
    [[nodiscard]] int characters() const { return m_characters; }
    [[nodiscard]] int lines() const { return m_lines; }
    [[nodiscard]] int tasks() const { return m_tasks.all; }
    [[nodiscard]] int tasksDone() const { return m_tasks.done; }
    [[nodiscard]] QString mistake() const { return m_mistake; }
    [[nodiscard]] int mistakeAt() const { return m_mistakeAt; }
    [[nodiscard]] int finds() const { return static_cast<int>(m_finds.size()); }
    [[nodiscard]] QString filter() const { return m_filter; }
    void setFilter(const QString& filter);

    // The editor's document, once.
    Q_INVOKABLE void attach(QQuickTextDocument* document);
    Q_INVOKABLE void setStyle(const QColor& faint, const QColor& accent, const QColor& fill,
                              const QColor& found, qreal size, bool signs, bool dark);
    // The part of the text that is on the screen, and how wide it is.
    Q_INVOKABLE void setRange(qreal top, qreal bottom, qreal width);
    // The cursor moved, by the mouse while `pressed`: the signs of its line show once the button is
    // up, as the text would move under a double click. cursorWanted() may follow, to skip what is
    // hidden.
    Q_INVOKABLE void cursorMoved(int position, int start, int end);
    Q_INVOKABLE void setPressed(bool pressed);
    Q_INVOKABLE void setFocused(bool focused);
    // What a key or a menu entry does; ids are those of core::formatNote(), and "enter", "space",
    // "row", "column", "row-gone", "column-gone", "backspace", "comment", "json-format",
    // "json-minify", "json-sort", "block-duplicate" and "block-delete". Gives what to select, as
    // apply().
    Q_INVOKABLE QPoint format(const QString& what, int start, int end);
    Q_INVOKABLE [[nodiscard]] bool inTable(int position) const;
    // Whether Backspace (`back`) or Delete would take away the edge of a table's cell.
    Q_INVOKABLE [[nodiscard]] bool atCellEdge(int position, bool back) const;
    // The copied address on the chosen words (NOT-107).
    Q_INVOKABLE QPoint pasteLink(int start, int end);
    // The block around a position, and moving it before the line at `to` (NOT-105).
    Q_INVOKABLE [[nodiscard]] QPoint blockAt(int position) const;
    Q_INVOKABLE QPoint moveBlock(int position, int to);
    Q_INVOKABLE void copyBlock(int position) const;
    // The code of the block at `position`, without its fences.
    Q_INVOKABLE void copyCode(int position) const;
    // Another language for that block.
    Q_INVOKABLE QPoint setCodeLanguage(int position, const QString& language);
    Q_INVOKABLE void toggleFold(int position);
    Q_INVOKABLE void foldAll(bool fold);
    Q_INVOKABLE [[nodiscard]] int lineStart(int line) const;
    // Where the line with this position starts.
    Q_INVOKABLE [[nodiscard]] int startOf(int position) const;
    // [{title, level, at}]
    Q_INVOKABLE [[nodiscard]] QVariantList headings() const;
    // What is before the cursor in its line, and whether a page's name is typed there: the place of
    // its "[[", or -1.
    Q_INVOKABLE [[nodiscard]] int linkStart(int position) const;

    Q_INVOKABLE void search(const QString& words, bool matchCase, bool wholeWord);
    // The next place after `from`, or before it; (-1, -1) when there is none.
    Q_INVOKABLE [[nodiscard]] QPoint next(int from, bool back);
    // Which of the finds starts at `position`, from 1, or 0.
    Q_INVOKABLE [[nodiscard]] int findNumber(int position) const;
    Q_INVOKABLE QPoint replaceAll(const QString& with);

signals:
    void marksChanged();
    void moved();
    void described();
    void findsChanged();
    void filterChanged();
    void foldsChanged();
    void cursorWanted(int position);

private:
    [[nodiscard]] bool isMarkdown() const;
    [[nodiscard]] bool isCode() const;
    std::optional<core::NoteEdit> editFor(const QString& what, qsizetype start, qsizetype end);
    [[nodiscard]] std::optional<core::NoteEdit> codeEdit(const QString& what, const QString& text,
                                                         qsizetype start, qsizetype end) const;
    [[nodiscard]] static std::optional<core::NoteEdit> jsonEdit(const QString& what,
                                                                const QString& text);
    void contentsChanged();
    void refresh();
    void hideLines();
    void markLines();
    void markBlock(const QTextBlock& block, QVariantList& marks);
    void describe();
    [[nodiscard]] int stopAt(int position, int before) const;
    [[nodiscard]] int tableStop(int position, int before) const;
    [[nodiscard]] QString picturePath(const QString& target) const;
    [[nodiscard]] QSize pictureSize(const QString& target);
    [[nodiscard]] QStringList blockTexts() const;

    QPointer<QTextDocument> m_document;
    QPointer<NoteHighlighter> m_highlighter; // The document owns it.
    QTimer m_refresh;                        // Once the change is through.
    QTimer m_reveal;                         // The signs of the line with the cursor.
    QTimer m_describe;
    QList<QTextCursor> m_folds; // At the start of each folded line.
    QHash<QString, QSize> m_pictures;
    QList<qsizetype> m_finds;
    core::NoteSearch m_search;
    QVariantList m_marks;
    QString m_file;
    QString m_folder;
    QString m_root;
    QString m_filter = QStringLiteral("all");
    QString m_mistake;
    core::NoteTasks m_tasks;
    core::NoteKind m_kind = core::NoteKind::Page;
    qreal m_top = 0;
    qreal m_bottom = 0;
    qreal m_width = 0;
    int m_position = 0;
    int m_line = 1;
    int m_column = 1;
    int m_chosen = 0;
    int m_words = 0;
    int m_characters = 0;
    int m_lines = 1;
    int m_mistakeAt = -1;
    int m_length = -1;  // Of the document, when the cursor moved last.
    int m_tableAt = -1; // In a table that was changed, whose columns are not lined up yet.
    bool m_pressed = false;
    bool m_focused = true;
    bool m_locked = false;
    bool m_hasPictures = false;
    bool m_hasTables = false;
    bool m_hidesLines = false;
};

} // namespace daylayer::app
