// SPDX-License-Identifier: GPL-3.0-or-later
#include "placeholder_highlighter.h"

#include "core/palette/snippet.h"

#include <QTextCharFormat>

namespace daylayer::app {

PlaceholderHighlighter::PlaceholderHighlighter(QObject* parent) : QSyntaxHighlighter(parent) {
    connect(this, &PlaceholderHighlighter::changed, this, &QSyntaxHighlighter::rehighlight);
}

void PlaceholderHighlighter::setTarget(QQuickTextDocument* target) {
    if (target != m_target) {
        m_target = target;
        setDocument(target == nullptr ? nullptr : target->textDocument());
        emit changed();
    }
}

void PlaceholderHighlighter::highlightBlock(const QString& text) {
    const QList<core::PlaceholderMark> marks = core::placeholderMarks(text, m_shorthand);
    for (const core::PlaceholderMark& mark : marks) {
        QTextCharFormat format;
        format.setForeground(mark.valid ? m_valid : m_wrong);
        format.setFontUnderline(!mark.valid);
        setFormat(static_cast<int>(mark.start), static_cast<int>(mark.length), format);
    }
}

} // namespace daylayer::app
