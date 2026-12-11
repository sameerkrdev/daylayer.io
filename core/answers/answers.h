// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

namespace daylayer::core {

struct Answer {
    QString text;     // For reading.
    QString detail;   // What was asked, or how to read the answer.
    QString copy;     // For the clipboard.
    bool keep = true; // Whether the calculator history may list it; a new password must not be.
};

// Direct answers to what was typed: calculations, unit and number-base conversions, dates, the
// time in other cities, colours, random values and text tools by name. All worked out on this
// computer. Empty when it is none of these.
[[nodiscard]] QList<Answer> answersTo(const QString& query, const QDateTime& now);

// The kinds of answer, for tests and for answersTo().
[[nodiscard]] QList<Answer> unitAnswers(const QString& query);
[[nodiscard]] QList<Answer> dateAnswers(const QString& query, const QDateTime& now);
[[nodiscard]] QList<Answer> colorAnswers(const QString& query);
[[nodiscard]] QList<Answer> generatorAnswers(const QString& query, const QDateTime& now);

} // namespace daylayer::core
