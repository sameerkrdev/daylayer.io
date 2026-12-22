// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/tools/manual.h"

#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <functional>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMostParts = 5;
constexpr qsizetype kMaxPart = 3000;
constexpr int kInHeading = 5;

struct Part {
    QString heading;
    QString text;
    int score = 0;
};

QString withoutFrontMatter(const QString& text) {
    const qsizetype end = text.startsWith(u"---\n") ? text.indexOf(u"\n---\n", 3) : -1;
    return end < 0 ? text : text.sliced(end + 5);
}

} // namespace

QString searchManual(const QList<ManualPage>& pages, const QString& question) {
    static const QRegularExpression kNoWord(uR"([^\w]+)"_s,
                                            QRegularExpression::UseUnicodePropertiesOption);
    static const QStringList kCommon{u"the"_s,  u"and"_s, u"how"_s,  u"can"_s, u"does"_s,
                                     u"what"_s, u"for"_s, u"with"_s, u"you"_s, u"daylayer"_s};
    QStringList words = question.toLower().split(kNoWord, Qt::SkipEmptyParts);
    words.removeIf([](const QString& word) { return word.size() < 3 || kCommon.contains(word); });
    words.removeDuplicates();

    QList<Part> parts;
    for (const ManualPage& page : pages) {
        QString title;
        const QStringList sections = withoutFrontMatter(page.text).split(u"\n#"_s);
        for (const QString& section : sections) {
            QString heading = section.section(u'\n', 0, 0);
            heading.remove(u'#');
            heading = heading.trimmed();
            if (title.isEmpty()) {
                title = heading;
            }
            Part part{.heading = title == heading ? title : title + u" > "_s + heading,
                      .text = section.section(u'\n', 1).trimmed().left(kMaxPart),
                      .score = 0};
            for (const QString& word : std::as_const(words)) {
                part.score += (part.heading.contains(word, Qt::CaseInsensitive) ? kInHeading : 0) +
                              static_cast<int>(std::min<qsizetype>(
                                  3, part.text.count(word, Qt::CaseInsensitive)));
            }
            if (part.score > 0 && !part.text.isEmpty()) {
                parts.append(part);
            }
        }
    }
    std::ranges::stable_sort(parts, std::greater(), &Part::score);
    QStringList result;
    for (const Part& part : parts.first(std::min(kMostParts, parts.size()))) {
        result.append(u"## "_s + part.heading + u"\n\n"_s + part.text);
    }
    return result.join(u"\n\n"_s);
}

} // namespace daylayer::core
