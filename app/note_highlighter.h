// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/notes/note_find.h"
#include "core/notes/note_text.h"

#include <QColor>
#include <QList>
#include <QSize>
#include <QSyntaxHighlighter>
#include <QTextCursor>
#include <QTimer>

#include <KSyntaxHighlighting/Repository>
#include <array>
#include <functional>
#include <memory>

namespace daylayer::app {

class CodePainter;

// Styles a note's Markdown while it is typed (NOT-055), and hides its signs but for those that the
// cursor touches (NOT-090). The cells of a table are moved under each other (NOT-142). The text
// stays plain Markdown: only how it is drawn changes, so what is saved, copied and found is always
// the whole text. app/note_view.cpp draws the bullets, boxes and lines that stand in for some of
// the signs. Code, in a block of a note or as a whole file, gets the colours of its language
// (NOT-103).
class NoteHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    struct Style {
        QColor faint; // Signs such as **, quotes and finished tasks.
        QColor accent;
        QColor fill;        // Behind code in a line.
        QColor found;       // Behind what the search found.
        QColor mark;        // Behind highlighted words.
        qreal size = 0;     // Of normal text, in points.
        bool signs = false; // Show every sign.
        bool dark = false;
    };

    // `pictureSize` says how large the picture of a line is drawn; empty for none.
    NoteHighlighter(QTextDocument* document, std::function<QSize(const QString&)> pictureSize);
    ~NoteHighlighter() override;
    Q_DISABLE_COPY_MOVE(NoteHighlighter)
    void setStyle(const Style& style);
    [[nodiscard]] const Style& style() const { return m_style; }
    // Markdown, or a file in this language; text of an unknown one has no styles.
    void setContent(bool markdown, const QString& language);
    // Where the cursor is, whose signs show; a line of -1 for nowhere.
    void setCursor(int line, int column);
    // How wide a table may be. A wider one shows its signs.
    void setRoom(qreal width) { m_room = width; }
    // Where the edges of the columns of a table's line are, from the left one to the right one;
    // empty when the line has signs.
    [[nodiscard]] static QList<qreal> columnsOf(const QTextBlock& block);
    [[nodiscard]] int line() const { return m_line; }
    void setSearch(const core::NoteSearch& search);
    // Two places in the text to point out, or -1.
    void setBrackets(int one, int other);

signals:
    // The columns of a table are somewhere else now.
    void tablesChanged();

protected:
    void highlightBlock(const QString& text) override;

private:
    void add(qsizetype start, qsizetype length, const QTextCharFormat& format);
    void hideSigns(const QString& text, const QList<core::NoteSpan>& spans);
    void colourCode(const QString& text, const QList<core::NoteSpan>& spans);
    void highlightMarkdown(const QString& text);
    [[nodiscard]] bool touches(const core::NoteSpan& span) const;
    bool layTable(const QString& text, const QList<core::NoteSpan>& spans);
    [[nodiscard]] qreal widthOf(const QString& text, qsizetype from, qsizetype to) const;
    void spread(qsizetype at, qreal width);
    void alignTables();
    bool makeRoom(const QString& text, const QList<core::NoteSpan>& spans);

    std::function<QSize(const QString&)> m_pictureSize;
    Style m_style;
    core::NoteSearch m_search;
    std::unique_ptr<KSyntaxHighlighting::Repository> m_languages; // Once there is code.
    std::unique_ptr<CodePainter> m_painter;
    QString m_language;
    std::array<int, 2> m_brackets{-1, -1};
    int m_line = -1;
    int m_column = 0;
    qreal m_room = 0;
    QList<QTextCursor> m_uneven; // In tables whose lines were laid out with other columns.
    QTimer m_align;
    bool m_aligning = false;
    bool m_markdown = true;
};

} // namespace daylayer::app
