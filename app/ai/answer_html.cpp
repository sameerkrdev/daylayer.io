// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/answer_html.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <QUrl>

#include <ranges>
#include <vector>

namespace daylayer::app {

using namespace Qt::StringLiterals;

void showMarks(QTextDocument& document) {
    static const QRegularExpression marks(
        u"<u>(.+?)</u>|(?<!=)==(?![\\s=])(.+?)(?<![\\s=])==(?!=)"_s);
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        if (block.blockFormat().hasProperty(QTextFormat::BlockCodeFence) ||
            block.blockFormat().hasProperty(QTextFormat::BlockCodeLanguage)) {
            continue;
        }
        for (auto match = marks.match(block.text()); match.hasMatch();
             match = marks.match(block.text(), match.capturedStart() + 1)) {
            QTextCursor cursor(block);
            const auto from = static_cast<int>(block.position() + match.capturedStart());
            cursor.setPosition(from + 1);
            if (cursor.charFormat().fontFixedPitch()) {
                continue;
            }
            const bool line = match.capturedLength(1) > 0;
            QTextCharFormat format;
            if (line) {
                format.setFontUnderline(true);
            } else {
                format.setBackground(QColor(255, 212, 59, 128));
            }
            const auto words = static_cast<int>(match.capturedLength(line ? 1 : 2));
            const int sign = line ? 3 : 2;
            cursor.setPosition(from);
            cursor.setPosition(from + sign, QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
            cursor.setPosition(from + words);
            cursor.setPosition(from + words + sign + (line ? 1 : 0), QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
            cursor.setPosition(from);
            cursor.setPosition(from + words, QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(format);
        }
    }
}

QString answerHtml(const QString& markdown, const QColor& link) {
    QTextDocument document;
    document.setUndoRedoEnabled(false);
    document.setMarkdown(markdown,
                         QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) |
                             QTextDocument::MarkdownNoHTML);
    showMarks(document);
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
