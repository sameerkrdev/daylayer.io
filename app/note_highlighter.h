// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QSyntaxHighlighter>

namespace daylayer::app {

// Styles a note's Markdown while it is typed (NOT-055). The text stays plain Markdown: only how it
// is drawn changes, so what is saved is exactly what is seen.
class NoteHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    struct Style {
        QColor faint; // Signs such as **, quotes and finished tasks.
        QColor accent;
        QColor fill;    // Behind code.
        qreal size = 0; // Of normal text, in points.
    };

    using QSyntaxHighlighter::QSyntaxHighlighter;
    void setStyle(const Style& style);

protected:
    void highlightBlock(const QString& text) override;

private:
    Style m_style;
};

} // namespace daylayer::app
