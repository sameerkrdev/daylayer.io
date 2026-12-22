// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/snippet.h"

#include <QDateTime>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// The fields of a quick link, in order: {query} for all the words, names such as {owner} and
// {repo}, one word each (CMD-018), and {argument name="..." default="..."} (CMD-030).
// Placeholders such as {clipboard} and {date} are not fields.
[[nodiscard]] inline QStringList linkFields(const QString& link) {
    QStringList result;
    for (const SnippetArgument& argument : snippetArguments(link, true)) {
        result.append(argument.name);
    }
    return result;
}

// `link` with its fields filled by name, percent-encoded. An empty one takes its default. The
// other placeholders are filled as in a snippet, `clipboard` being what is copied.
[[nodiscard]] inline QString fillLinkFields(const QString& link,
                                            const QHash<QString, QString>& values,
                                            const QString& clipboard = {}) {
    return expandSnippet(link, {.now = QDateTime::currentDateTime(),
                                .clipboard = {clipboard},
                                .arguments = values,
                                .encode = true});
}

// `link` with its fields filled from `words`, percent-encoded: a word each in order, the last
// field taking the rest. So {query} alone takes all of them.
[[nodiscard]] inline QString fillLink(const QString& link, const QString& words,
                                      const QString& clipboard = {}) {
    const QStringList fields = linkFields(link);
    const QStringList parts = words.split(u' ', Qt::SkipEmptyParts);
    QHash<QString, QString> values;
    for (qsizetype i = 0; i < fields.size(); ++i) {
        values.insert(fields.at(i),
                      i + 1 < fields.size() ? parts.value(i) : parts.mid(i).join(u' '));
    }
    return fillLinkFields(link, values, clipboard);
}

} // namespace daylayer::core
