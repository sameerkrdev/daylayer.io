// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/script_file.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

QString scriptField(const QString& head, const QString& field) {
    const QRegularExpression pattern(u"^\\W*@(?:daylayer|raycast)\\."_s + field + u"\\s+(.+)$"_s,
                                     QRegularExpression::MultilineOption);
    return pattern.match(head).captured(1).trimmed();
}

ScriptArgument scriptArgument(const QString& json) {
    const QJsonObject object = QJsonDocument::fromJson(json.toUtf8()).object();
    ScriptArgument argument{.prompt = object.value(u"placeholder"_s).toString(),
                            .choices = {},
                            .secret = object.value(u"type"_s).toString() == u"password",
                            .optional = object.value(u"optional"_s).toBool(),
                            .encoded = object.value(u"percentEncoded"_s).toBool()};
    if (object.value(u"type"_s).toString() == u"dropdown") {
        const QJsonArray data = object.value(u"data"_s).toArray();
        for (const QJsonValue entry : data) {
            const QJsonObject choice = entry.toObject();
            const QString value = choice.value(u"value"_s).toString();
            if (!value.isEmpty()) {
                argument.choices.append({choice.value(u"title"_s).toString(value), value});
            }
        }
    }
    return argument;
}

ScriptMode scriptMode(const QString& word) {
    if (word == u"silent") {
        return ScriptMode::Silent;
    }
    if (word == u"compact") {
        return ScriptMode::Compact;
    }
    return word == u"inline" ? ScriptMode::Inline : ScriptMode::Full;
}

int refreshSeconds(const QString& time) {
    static const QRegularExpression form(u"^(\\d{1,5})([smhd])$"_s);
    const QRegularExpressionMatch match = form.match(time);
    if (!match.hasMatch()) {
        return 0;
    }
    constexpr int kLeast = 10;
    constexpr int kMost = 30 * 86'400;
    int length = 1;
    switch (match.captured(2).at(0).unicode()) {
    case u'm':
        length = 60;
        break;
    case u'h':
        length = 3600;
        break;
    case u'd':
        length = 86'400;
        break;
    default:
        break;
    }
    // 99999 days would not fit an int.
    const qint64 seconds = match.captured(1).toLongLong() * length;
    return static_cast<int>(std::clamp<qint64>(seconds, kLeast, kMost));
}

QString scriptPath(const QString& path, const QString& folder, const QString& home) {
    if (path.isEmpty() || path.contains(u"://")) {
        return {};
    }
    if (path == u"~" || path.startsWith(u"~/")) {
        return QDir::cleanPath(home + path.sliced(1));
    }
    return QDir::cleanPath(path.startsWith(u'/') ? path : folder + u'/' + path);
}

QByteArray scriptTemplate(const QString& title, ScriptLanguage language) {
    const bool python = language == ScriptLanguage::Python;
    QString text = python ? u"#!/usr/bin/env python3\n"_s : u"#!/bin/sh\n"_s;
    // One line: the title must not end the comment.
    text += u"# @daylayer.title %1\n"_s.arg(title.simplified());
    text += u"# @daylayer.description What it does\n"
            "# @daylayer.icon ⚡\n"
            "# @daylayer.packageName Scripts\n"
            "# silent closes the palette; fullOutput shows what the script prints, compact its\n"
            "# last line, and inline its first line beside its name, again after refreshTime.\n"
            "# @daylayer.mode fullOutput\n"
            "# Put an @ before daylayer in a line below to use it.\n"
            "# daylayer.currentDirectoryPath ~/Documents\n"
            "# daylayer.needsConfirmation true\n"
            "# daylayer.refreshTime 1h\n"
            "# daylayer.argument1 { \"type\": \"text\", \"placeholder\": \"A name\" }\n\n"_s;
    text +=
        python ? u"import sys\n\nprint(\"Hello\", *sys.argv[1:])\n"_s : u"echo \"Hello $*\"\n"_s;
    return text.toUtf8();
}

QString scriptFileName(const QString& title, ScriptLanguage language) {
    static const QRegularExpression other(u"[^a-z0-9]+"_s);
    constexpr qsizetype kMost = 60;
    QString name = title.toLower().replace(other, u"-"_s).left(kMost);
    while (name.startsWith(u'-')) {
        name.removeFirst();
    }
    while (name.endsWith(u'-')) {
        name.chop(1);
    }
    return (name.isEmpty() ? u"script"_s : name) +
           (language == ScriptLanguage::Python ? u".py"_s : u".sh"_s);
}

} // namespace daylayer::core
