// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/system/diagnostics.h"

#include <QRegularExpression>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

QString cleaned(QString text, const QStringList& longestFirst) {
    constexpr qsizetype kMost = 200;
    text.remove(QRegularExpression(u"[\\p{Cc}\\p{Cf}]"_s));
    for (const QString& word : longestFirst) {
        const QRegularExpression whole(u"(?<![\\p{L}\\p{N}])"_s + QRegularExpression::escape(word) +
                                           u"(?![\\p{L}\\p{N}])"_s,
                                       QRegularExpression::CaseInsensitiveOption);
        text.replace(whole, u"…"_s);
    }
    return text.left(kMost);
}

} // namespace

QString diagnosticsText(const QList<Fact>& facts, const QStringList& privateWords) {
    QStringList words = privateWords;
    words.removeIf([](const QString& word) { return word.trimmed().isEmpty(); });
    std::ranges::sort(words, std::ranges::greater(), &QString::size);
    QString result;
    QString section;
    for (const Fact& fact : facts) {
        if (fact.section != section || result.isEmpty()) {
            section = fact.section;
            result += (result.isEmpty() ? u""_s : u"\n"_s) + section + u'\n';
        }
        result += u"- "_s + fact.name + u": "_s + cleaned(fact.value, words) + u'\n';
    }
    return result;
}

QString systemName(const QString& osRelease) {
    static const QRegularExpression line(u"^PRETTY_NAME=[\"']?([^\"'\\n]*)"_s,
                                         QRegularExpression::MultilineOption);
    return line.match(osRelease).captured(1).trimmed();
}

} // namespace daylayer::core
