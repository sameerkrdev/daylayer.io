// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>

namespace daylayer::core {

// A piece of an answer: Markdown, or the code between two ``` fences.
struct AnswerBlock {
    bool code = false;
    QString language;
    QString text;

    bool operator==(const AnswerBlock&) const = default;
};

// An answer in its pieces. A fence that is still open, as while the answer arrives, holds
// everything after it.
[[nodiscard]] QList<AnswerBlock> answerBlocks(const QString& answer);

} // namespace daylayer::core
