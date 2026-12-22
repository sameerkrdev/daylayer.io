// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/answers.h"

#include "core/answers/calculator.h"

#include <QRegularExpression>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

// A number answer as someone with a decimal comma writes it: "1.234,5".
Answer withDecimalComma(Answer answer) {
    static const QRegularExpression number(u"^-?[0-9]+(?:\\.[0-9]+)?$"_s);
    if (!number.match(answer.copy).hasMatch()) {
        return answer; // A date, a colour, a password: not a number.
    }
    static const QRegularExpression separator(u"(?<=[0-9])[.,](?=[0-9])"_s);
    for (const QRegularExpressionMatch& match : separator.globalMatch(answer.text)) {
        QChar& c = answer.text[match.capturedStart()];
        c = c == u',' ? u'.' : u',';
    }
    answer.copy.replace(u'.', u',');
    return answer;
}

} // namespace

QString withDecimalPoint(const QString& text) {
    static const QRegularExpression list(u"\\b(?:min|max|sum|avg|average|mean|gcd|lcm|pick)\\b"_s,
                                         QRegularExpression::CaseInsensitiveOption);
    const bool semicolons = text.contains(u';');
    if (!semicolons && list.match(text).hasMatch()) {
        return text;
    }
    static const QRegularExpression number(
        u"(?<![\\w.,])[0-9][0-9.,]*[0-9](?![\\w.,]*[.,][0-9])"_s);
    static const QRegularExpression thousands(u"^[1-9][0-9]{0,2}(?:,[0-9]{3})+$"_s);
    static const QRegularExpression points(u"^[1-9][0-9]{0,2}(?:\\.[0-9]{3}){2,}$"_s);
    QString result;
    qsizetype last = 0;
    for (const QRegularExpressionMatch& match : number.globalMatch(text)) {
        QString digits = match.captured();
        const qsizetype comma = digits.lastIndexOf(u',');
        const qsizetype point = digits.lastIndexOf(u'.');
        if (comma > point && point >= 0) { // 1.234,5
            digits.remove(u'.').replace(u',', u'.');
        } else if (points.match(digits).hasMatch()) { // 1.234.567
            digits.remove(u'.');
        } else if (point < 0 && digits.count(u',') == 1 && !thousands.match(digits).hasMatch()) {
            digits.replace(u',', u'.');
        }
        result += text.sliced(last, match.capturedStart() - last) + digits;
        last = match.capturedEnd();
    }
    result += text.sliced(last);
    return semicolons ? result.replace(u';', u',') : result;
}

QString ungrouped(const QString& shown, bool decimalComma) {
    return QString(shown).remove(decimalComma ? u'.' : u',');
}

namespace {

// With a point as the decimal sign.
QList<Answer> pointAnswers(const QString& query, const QDateTime& now,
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

} // namespace

QList<Answer> answersTo(const QString& query, const QDateTime& now,
                        const AnswerSettings& settings) {
    if (!settings.decimalComma) {
        return pointAnswers(query, now, settings);
    }
    AnswerSettings plain = settings;
    plain.decimalComma = false;
    QList<Answer> result = pointAnswers(withDecimalPoint(query), now, plain);
    for (Answer& answer : result) {
        answer = withDecimalComma(answer);
    }
    return result;
}

} // namespace daylayer::core
