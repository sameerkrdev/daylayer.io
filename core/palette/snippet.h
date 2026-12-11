// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QLocale>
#include <QRegularExpression>
#include <QString>
#include <QUuid>

namespace daylayer::core {

// A snippet with {date}, {time}, {uuid} and {clipboard} filled in.
[[nodiscard]] inline QString expandSnippet(QString text, const QString& clipboard,
                                           const QDateTime& now) {
    const QLocale locale;
    // "{date+3}" is in three days, "{date-1}" was yesterday.
    static const QRegularExpression shifted(QStringLiteral("\\{date([+-]\\d{1,4})\\}"));
    for (auto match = shifted.match(text); match.hasMatch(); match = shifted.match(text)) {
        text.replace(
            match.capturedStart(), match.capturedLength(),
            locale.toString(now.date().addDays(match.captured(1).toInt()), QLocale::ShortFormat));
    }
    return text.replace(QStringLiteral("{date}"), locale.toString(now.date(), QLocale::ShortFormat))
        .replace(QStringLiteral("{time}"), locale.toString(now.time(), QLocale::ShortFormat))
        .replace(QStringLiteral("{uuid}"), QUuid::createUuid().toString(QUuid::WithoutBraces))
        .replace(QStringLiteral("{clipboard}"),
                 clipboard); // Last: what it holds is not looked through.
}

} // namespace daylayer::core
