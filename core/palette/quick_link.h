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

// `link` with its fields filled from `words`, percent-encoded: a word each in order, the last
// field taking the rest. So {query} alone takes all of them. An empty field takes its default.
// The other placeholders are filled as in a snippet, `clipboard` being what is copied.
[[nodiscard]] inline QString fillLink(const QString& link, const QString& words,
                                      const QString& clipboard = {}) {
    const QStringList fields = linkFields(link);
    const QStringList parts = words.split(u' ', Qt::SkipEmptyParts);
    SnippetContext context{
        .now = QDateTime::currentDateTime(), .clipboard = {clipboard}, .encode = true};
    for (qsizetype i = 0; i < fields.size(); ++i) {
        context.arguments.insert(fields.at(i),
                                 i + 1 < fields.size() ? parts.value(i) : parts.mid(i).join(u' '));
    }
    return expandSnippet(link, context);
}

} // namespace daylayer::core
