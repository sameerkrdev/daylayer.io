// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/fuzzy.h"

#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

namespace daylayer::core {

namespace {

constexpr int kSame = 100;
constexpr int kStart = 90;
constexpr int kWordStart = 75;
constexpr int kInitials = 70;
constexpr int kInside = 50;
constexpr int kInOrder = 25;
constexpr int kLater = 10;
constexpr qsizetype kMinInOrder = 3; // Shorter terms would match nearly everything.

bool startsWord(const QString& text, qsizetype at) {
    if (at == 0 || !text.at(at - 1).isLetterOrNumber()) {
        return text.at(at).isLetterOrNumber();
    }
    return text.at(at).isUpper() && text.at(at - 1).isLower(); // "LibreOffice".
}

int insideScore(const QString& term, const QString& text) {
    int best = 0;
    for (qsizetype at = text.indexOf(term, 0, Qt::CaseInsensitive); at >= 0;
         at = text.indexOf(term, at + 1, Qt::CaseInsensitive)) {
        best = std::max(best, startsWord(text, at) ? kWordStart : kInside);
    }
    return best;
}

int looseScore(const QString& term, const QString& text, bool anywhere) {
    QString initials;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (startsWord(text, i)) {
            initials += text.at(i);
        }
    }
    if (term.size() > 1 && initials.startsWith(term, Qt::CaseInsensitive)) {
        return kInitials;
    }
    if (term.size() < (anywhere ? 2 : kMinInOrder) ||
        (!anywhere && !text.startsWith(term.at(0), Qt::CaseInsensitive))) {
        return 0;
    }
    qsizetype at = 0;
    for (const QChar c : term) {
        at = text.indexOf(c, at, Qt::CaseInsensitive);
        if (at < 0) {
            return 0;
        }
        ++at;
    }
    return text.startsWith(term.at(0), Qt::CaseInsensitive) ? kInOrder : kLater;
}

int termScore(const QString& term, const QString& text, Match match) {
    if (text.compare(term, Qt::CaseInsensitive) == 0) {
        return kSame;
    }
    if (text.startsWith(term, Qt::CaseInsensitive)) {
        return kStart;
    }
    const int inside = insideScore(term, text);
    return inside > 0 || match == Match::Strict ? inside
                                                : looseScore(term, text, match == Match::Loose);
}

} // namespace

int matchScore(const QString& query, const QString& text, Match match) {
    const QString whole = query.simplified();
    if (whole.isEmpty() || text.isEmpty()) {
        return 0;
    }
    const QStringList terms = whole.split(u' ');
    if (terms.size() > 1 && text.startsWith(whole, Qt::CaseInsensitive)) {
        return text.size() == whole.size() ? kSame : kStart;
    }
    int total = 0;
    for (const QString& term : terms) {
        const int score = termScore(term, text, match);
        if (score == 0) {
            return 0;
        }
        total += score;
    }
    return std::max(1, total / static_cast<int>(terms.size()));
}

bool startsWords(const QString& query, const QString& name) {
    static const QRegularExpression between(QStringLiteral("[^\\w]+"),
                                            QRegularExpression::UseUnicodePropertiesOption);
    QStringList words = query.split(between, Qt::SkipEmptyParts);
    words.removeIf([](const QString& word) {
        return word.compare(u"and", Qt::CaseInsensitive) == 0 ||
               word.compare(u"from", Qt::CaseInsensitive) == 0;
    });
    const QStringList names = name.split(between, Qt::SkipEmptyParts);
    return words.join(QString()).size() >= 3 &&
           std::ranges::all_of(words, [&names](const QString& word) {
               return std::ranges::any_of(names, [&word](const QString& one) {
                   return one.startsWith(word, Qt::CaseInsensitive);
               });
           });
}

} // namespace daylayer::core
