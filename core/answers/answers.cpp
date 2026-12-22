// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/answers.h"

#include "core/answers/calculator.h"

#include <QRegularExpression>

namespace daylayer::core {

using namespace Qt::StringLiterals;

QList<Answer> answersTo(const QString& query, const QDateTime& now,
                        const AnswerSettings& settings) {
    // "what is 20% of 80", "2 + 2 =": the question around the sum is left out.
    static const QRegularExpression filler(
        u"^(?:what\\s+is|what's|whats|how\\s+much\\s+is|calculate|convert)\\s+|\\s*[=?]+$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const QString text = query.simplified().remove(filler);
    for (QList<Answer> found : {colorAnswers(text), moneyAnswers(text), unitAnswers(text, settings),
                                dateAnswers(text, now), generatorAnswers(query.trimmed(), now)}) {
        if (!found.isEmpty()) {
            return found;
        }
    }
    if (!looksLikeCalculation(text)) {
        return {};
    }
    const auto value = calculate(text);
    if (!value) {
        return {};
    }
    return {{.text = formatGrouped(*value), .detail = text, .copy = formatNumber(*value)}};
}

} // namespace daylayer::core
