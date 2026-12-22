// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_highlighter.h"

#include "core/notes/note_text.h"

#include <QFontDatabase>
#include <QTextCharFormat>

#include <algorithm>
#include <array>

namespace daylayer::app {

namespace {

using Kind = core::NoteSpan::Kind;

constexpr std::array kHeadingSizes{1.6, 1.35, 1.2, 1.1, 1.05, 1.0};

QTextCharFormat formatOf(const core::NoteSpan& span, const NoteHighlighter::Style& style) {
    QTextCharFormat format;
    switch (span.kind) {
    case Kind::Marker:
    case Kind::Quote:
        format.setForeground(style.faint);
        break;
    case Kind::Heading:
        format.setFontWeight(QFont::Bold);
        if (style.size > 0) {
            format.setFontPointSize(style.size *
                                    kHeadingSizes.at(static_cast<std::size_t>(span.level - 1)));
        }
        break;
    case Kind::Bold:
        format.setFontWeight(QFont::Bold);
        break;
    case Kind::Italic:
        format.setFontItalic(true);
        break;
    case Kind::Strike:
        format.setFontStrikeOut(true);
        break;
    case Kind::Code:
    case Kind::CodeBlock:
        format.setFontFamilies(QFontDatabase::systemFont(QFontDatabase::FixedFont).families());
        format.setBackground(style.fill);
        break;
    case Kind::ListMark:
        format.setForeground(style.accent);
        format.setFontWeight(QFont::DemiBold);
        break;
    case Kind::Done:
        format.setForeground(style.faint);
        format.setFontStrikeOut(true);
        break;
    case Kind::Link:
    case Kind::Image:
        format.setForeground(style.accent);
        format.setFontUnderline(true);
        break;
    }
    return format;
}

} // namespace

void NoteHighlighter::setStyle(const Style& style) {
    m_style = style;
    rehighlight();
}

void NoteHighlighter::highlightBlock(const QString& text) {
    int fence = std::max(previousBlockState(), 0); // -1 for the first line.
    const QList<core::NoteSpan> spans = core::noteSpans(text, fence);
    setCurrentBlockState(fence);
    for (const core::NoteSpan& span : spans) {
        const QTextCharFormat added = formatOf(span, m_style);
        const auto end = static_cast<int>(span.start + span.length);
        for (int at = static_cast<int>(span.start); at < end; ++at) {
            QTextCharFormat merged = format(at); // Bold in a heading, a link in bold and so on.
            merged.merge(added);
            setFormat(at, 1, merged);
        }
    }
}

} // namespace daylayer::app
