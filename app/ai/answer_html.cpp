// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/answer_html.h"

#include <QCoreApplication>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <QUrl>

#include <ranges>
#include <vector>

namespace daylayer::app {

using namespace Qt::StringLiterals;

QString answerHtml(const QString& markdown, const QColor& link) {
    QTextDocument document;
    document.setUndoRedoEnabled(false);
    document.setMarkdown(markdown,
                         QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) |
                             QTextDocument::MarkdownNoHTML);
    struct Piece {
        int position;
        int length;
        QTextCharFormat format;
    };
    std::vector<Piece> pieces;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            if (fragment.charFormat().isImageFormat() || fragment.charFormat().isAnchor()) {
                pieces.push_back({.position = fragment.position(),
                                  .length = fragment.length(),
                                  .format = fragment.charFormat()});
            }
        }
    }
    // From the end, so that the positions stay right.
    for (const Piece& piece : std::views::reverse(pieces)) {
        QTextCursor cursor(&document);
        cursor.setPosition(piece.position);
        cursor.setPosition(piece.position + piece.length, QTextCursor::KeepAnchor);
        if (piece.format.isImageFormat()) {
            const QString about = piece.format.property(QTextFormat::ImageAltText).toString();
            cursor.insertText(about.isEmpty()
                                  ? QCoreApplication::translate("ai", "[picture]")
                                  : QCoreApplication::translate("ai", "[picture: %1]").arg(about),
                              QTextCharFormat());
            continue;
        }
        const QString scheme = QUrl(piece.format.anchorHref()).scheme();
        QTextCharFormat format = piece.format;
        if (scheme == u"https" || scheme == u"http" || scheme == u"mailto") {
            format.setForeground(link);
        } else {
            format.setAnchor(false);
            format.setAnchorHref({});
            format.clearForeground();
            format.setFontUnderline(false);
        }
        cursor.setCharFormat(format);
    }
    // The body only: its element sets a font, which is Qt Quick's to choose.
    const QString html = document.toHtml();
    const qsizetype body = html.indexOf(u"<body"_s);
    const qsizetype start = html.indexOf(u'>', body) + 1;
    return u"<style>p, li { white-space: pre-wrap; }</style>"_s +
           html.sliced(start, html.lastIndexOf(u"</body>"_s) - start);
}

} // namespace daylayer::app
