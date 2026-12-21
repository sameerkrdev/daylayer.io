// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace daylayer::core {

// The fields of a quick link, in order: {query} for all the words, or names such as {owner} and
// {repo}, one word each (CMD-018). {clipboard} is not one: the clipboard fills it.
[[nodiscard]] inline QStringList linkFields(const QString& link) {
    static const QRegularExpression field(QStringLiteral("\\{([A-Za-z][A-Za-z0-9_-]*)\\}"));
    QStringList result;
    for (const QRegularExpressionMatch& match : field.globalMatch(link)) {
        const QString name = match.captured(1);
        if (name != u"clipboard" && !result.contains(name)) {
            result.append(name);
        }
    }
    return result;
}

// `link` with its fields filled from `words`, percent-encoded: a word each in order, the last
// field taking the rest. So {query} alone takes all of them.
[[nodiscard]] inline QString fillLink(QString link, const QString& words) {
    const QStringList fields = linkFields(link);
    const QStringList parts = words.split(u' ', Qt::SkipEmptyParts);
    for (qsizetype i = 0; i < fields.size(); ++i) {
        const QString value = i + 1 < fields.size() ? parts.value(i) : parts.mid(i).join(u' ');
        link.replace(u'{' + fields.at(i) + u'}',
                     QString::fromLatin1(QUrl::toPercentEncoding(value)));
    }
    return link;
}

} // namespace daylayer::core
