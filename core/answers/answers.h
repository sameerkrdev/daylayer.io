// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace daylayer::core {

struct Answer {
    QString text;     // For reading.
    QString detail;   // What was asked, or how to read the answer.
    QString copy;     // For the clipboard.
    bool keep = true; // Whether the calculator history may list it; a new password must not be.
    QString swap{};   // The question the other way round ("10 mi in km"), if it has one.
};

// What the user set: CSS pixels to the rem.
struct AnswerSettings {
    double remPixels = 16;
};

// Direct answers to what was typed: calculations, unit and number-base conversions, dates, the
// time in other cities, colours, random values and text tools by name. All worked out on this
// computer. Empty when it is none of these.
[[nodiscard]] QList<Answer> answersTo(const QString& query, const QDateTime& now,
                                      const AnswerSettings& settings = {});

// The kinds of answer, for tests and for answersTo().
[[nodiscard]] QList<Answer> unitAnswers(const QString& query, const AnswerSettings& settings = {});
[[nodiscard]] QList<Answer> dateAnswers(const QString& query, const QDateTime& now);
[[nodiscard]] QList<Answer> colorAnswers(const QString& query);
[[nodiscard]] QList<Answer> generatorAnswers(const QString& query, const QDateTime& now);
// Tips, discounts, tax, splitting a bill, compound interest and percentage changes.
[[nodiscard]] QList<Answer> moneyAnswers(const QString& query);

// A length of time for reading: "2 h 25 min", "1 d 3 h", "45 s".
[[nodiscard]] QString timeSpan(double seconds);

// Text to translate, and the languages as ISO 639-1 codes ("de", "zh-CN").
struct Translation {
    QString text;
    QString from;
    QString to;
};
// "translate hello to german", "translate hallo from german to english", "hello in german".
// Languages left out are `from` and `to`; when both would be the same, the other one is taken.
[[nodiscard]] std::optional<Translation> translationAsked(const QString& query, const QString& from,
                                                          const QString& to);
// "German" for "de"; empty for a language it does not know.
[[nodiscard]] QString languageName(const QString& code);
// Every language translationAsked() knows, as codes.
[[nodiscard]] QStringList languageCodes();

} // namespace daylayer::core
