// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/answer_blocks.h"

#include <QRegularExpression>

namespace daylayer::core {

using namespace Qt::StringLiterals;

QList<AnswerBlock> answerBlocks(const QString& answer) {
    // Indented fences belong to a list and stay in its Markdown.
    static const QRegularExpression kFence(u"^(`{3,}|~{3,})\\s*([^`\\s]*)[^`]*$"_s);
    QList<AnswerBlock> blocks;
    AnswerBlock current;
    QString fence; // The open one.
    const auto close = [&blocks, &current](bool keepEmpty) {
        while (current.text.endsWith(u'\n')) {
            current.text.chop(1);
        }
        if (keepEmpty || !current.text.trimmed().isEmpty()) {
            blocks.append(current);
        }
        current = {};
    };
    for (const QString& line : answer.split(u'\n')) {
        const QRegularExpressionMatch match = kFence.match(line);
        if (fence.isEmpty() && match.hasMatch()) {
            close(false);
            fence = match.captured(1);
            current.code = true;
            current.language = match.captured(2);
        } else if (!fence.isEmpty() && match.hasMatch() && match.captured(1).startsWith(fence) &&
                   match.captured(2).isEmpty()) {
            close(true);
            fence.clear();
        } else {
            current.text += line + u'\n';
        }
    }
    close(!fence.isEmpty());
    return blocks;
}

} // namespace daylayer::core
