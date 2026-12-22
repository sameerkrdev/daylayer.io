// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/snippet_files.h"

#include "core/palette/snippet_imports.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace daylayer::core {

using namespace Qt::StringLiterals;
using Entry = PaletteStore::Entry;

namespace {

void addExtras(QJsonObject& object, const Entry& entry) {
    if (!entry.tags.isEmpty()) {
        object.insert(u"tags"_s, QJsonArray::fromStringList(entry.tags));
    }
    if (entry.pinned) {
        object.insert(u"pinned"_s, true);
    }
    if (!entry.icon.isEmpty()) {
        object.insert(u"icon"_s, entry.icon);
    }
    if (entry.hidden) {
        object.insert(u"hidden"_s, true);
    }
}

Entry extrasOf(const QJsonObject& object) {
    return {.tags = object.value(u"tags"_s).toVariant().toStringList(),
            .pinned = object.value(u"pinned"_s).toBool(),
            .icon = object.value(u"icon"_s).toString(),
            .hidden = object.value(u"hidden"_s).toBool()};
}

QByteArray toJson(const QJsonArray& array) {
    return QJsonDocument(array).toJson(QJsonDocument::Indented);
}

// A YAML scalar on one line: "double" (with \n and the like), 'single', or plain.
QString scalar(QString value) {
    value = value.trimmed();
    if (value.startsWith(u'"')) {
        QString result;
        for (qsizetype i = 1; i < value.size() && value.at(i) != u'"'; ++i) {
            if (value.at(i) != u'\\' || i + 1 >= value.size()) {
                result += value.at(i);
                continue;
            }
            const QChar next = value.at(++i);
            if (next == u'n') {
                result += u'\n';
            } else {
                result += next == u't' ? u'\t' : next;
            }
        }
        return result;
    }
    if (value.startsWith(u'\'')) {
        const qsizetype end = value.lastIndexOf(u'\'');
        return value.mid(1, end > 0 ? end - 1 : -1).replace(u"''"_s, u"'"_s);
    }
    const qsizetype comment = value.indexOf(u" #"_s);
    return (comment < 0 ? value : value.left(comment)).trimmed();
}

qsizetype indentOf(const QString& line) {
    qsizetype indent = 0;
    while (indent < line.size() && line.at(indent) == u' ') {
        ++indent;
    }
    return indent;
}

Entry espansoMatch(const QHash<QString, QString>& fields) {
    QString trigger = fields.value(u"trigger"_s);
    if (trigger.isEmpty() && fields.contains(u"triggers"_s)) {
        QString list = fields.value(u"triggers"_s).trimmed();
        list = list.mid(1, list.size() - 2); // [":a", ":b"]: the first.
        trigger = scalar(list.section(u',', 0, 0));
    }
    const QString label = fields.value(u"label"_s);
    return {.name = label.isEmpty() ? trigger : label,
            .value = QString(fields.value(u"replace"_s)).replace(u"$|$"_s, u"{cursor}"_s),
            .keyword = trigger};
}

// shortcut: the part of Espanso's YAML that plain matches use (trigger, triggers, label, replace
// with plain, quoted and block values); vars, forms and images are left out. A YAML library
// would read all of it.
// NOLINTNEXTLINE(readability-function-cognitive-complexity): one pass over the lines.
QList<Entry> fromEspanso(const QString& text) {
    const QStringList lines = QString(text).remove(u'\r').split(u'\n');
    QList<Entry> result;
    QHash<QString, QString> fields;
    const auto finish = [&] {
        if (fields.contains(u"replace"_s)) {
            if (const Entry entry = espansoMatch(fields); !entry.name.isEmpty()) {
                result.append(entry);
            }
        }
        fields.clear();
    };
    static const QRegularExpression pair(u"^([\\w-]+):\\s*(.*)$"_s);
    qsizetype itemIndent = -1;
    qsizetype keyIndent = -1;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        qsizetype indent = indentOf(lines.at(i));
        QString line = lines.at(i).mid(indent);
        if (line.isEmpty() || line.startsWith(u'#')) {
            continue;
        }
        if (line == u"-" || line.startsWith(u"- ")) {
            if (itemIndent >= 0 && indent > itemIndent) {
                continue; // A list inside a match, such as its vars.
            }
            finish();
            itemIndent = indent;
            keyIndent = indent + 2;
            indent = keyIndent;
            line = line.mid(2).trimmed();
        }
        const QRegularExpressionMatch match = pair.match(line);
        if (indent != keyIndent || !match.hasMatch()) {
            continue; // "matches:", and what is nested deeper, such as vars.
        }
        const QString value = match.captured(2).trimmed();
        if (!value.startsWith(u'|') && !value.startsWith(u'>')) {
            fields.insert(match.captured(1),
                          match.captured(1) == u"triggers" ? value : scalar(value));
            continue;
        }
        // A block: the lines indented deeper than the key.
        QStringList block;
        qsizetype blockIndent = -1;
        while (i + 1 < lines.size() &&
               (lines.at(i + 1).trimmed().isEmpty() || indentOf(lines.at(i + 1)) > keyIndent)) {
            const QString& next = lines.at(++i);
            if (blockIndent < 0 && !next.trimmed().isEmpty()) {
                blockIndent = indentOf(next);
            }
            block.append(next.trimmed().isEmpty() ? QString() : next.mid(blockIndent));
        }
        while (!block.isEmpty() && block.constLast().isEmpty()) {
            block.removeLast();
        }
        QString joined = block.join(value.startsWith(u'>') ? u' ' : u'\n');
        if (!value.endsWith(u'-')) {
            joined += u'\n';
        }
        fields.insert(match.captured(1), joined);
    }
    finish();
    return result;
}

QList<Entry> fromAlfred(const QJsonObject& snippet) {
    static const QRegularExpression older(u"\\{clipboard:(\\d+)\\}"_s);
    const QString name = snippet.value(u"name"_s).toString();
    const QString keyword = snippet.value(u"keyword"_s).toString();
    return {{.name = name.isEmpty() ? keyword : name,
             .value =
                 snippet.value(u"snippet"_s).toString().replace(older, u"{clipboard offset=\\1}"_s),
             .keyword = keyword}};
}

} // namespace

QByteArray snippetsToJson(const QList<Entry>& snippets) {
    QJsonArray array;
    for (const Entry& snippet : snippets) {
        QJsonObject object{{u"name"_s, snippet.name}, {u"text"_s, snippet.value}};
        if (!snippet.keyword.isEmpty()) {
            object.insert(u"keyword"_s, snippet.keyword);
        }
        addExtras(object, snippet);
        array.append(object);
    }
    return toJson(array);
}

QByteArray linksToJson(const QList<Entry>& links) {
    QJsonArray array;
    for (const Entry& link : links) {
        QJsonObject object{{u"name"_s, link.name}, {u"link"_s, link.value}};
        if (!link.app.isEmpty()) {
            object.insert(u"openWith"_s, link.app);
        }
        addExtras(object, link);
        array.append(object);
    }
    return toJson(array);
}

QList<Entry> snippetsFromFile(const QByteArray& data) {
    QJsonParseError error{};
    const QJsonDocument json = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError) {
        if (data.trimmed().startsWith("<")) {
            return snippetsFromTextExpander(data.trimmed());
        }
        const QList<Entry> espanso = fromEspanso(QString::fromUtf8(data));
        return espanso.isEmpty() ? snippetsFromCsv(data) : espanso;
    }
    if (json.isObject()) {
        const QJsonObject alfred = json.object().value(u"alfredsnippet"_s).toObject();
        return alfred.isEmpty() ? QList<Entry>() : fromAlfred(alfred);
    }
    QList<Entry> result;
    const QJsonArray array = json.array();
    for (const QJsonValue item : array) {
        const QJsonObject object = item.toObject();
        Entry entry = extrasOf(object);
        entry.name = object.value(u"name"_s).toString();
        entry.value = object.value(u"text"_s).toString();
        entry.keyword = object.value(u"keyword"_s).toString();
        if (!entry.name.isEmpty() && !entry.value.isEmpty()) {
            result.append(entry);
        }
    }
    return result;
}

QList<Entry> linksFromJson(const QByteArray& data) {
    QList<Entry> result;
    const QJsonArray array = QJsonDocument::fromJson(data).array();
    for (const QJsonValue item : array) {
        const QJsonObject object = item.toObject();
        Entry entry = extrasOf(object);
        entry.name = object.value(u"name"_s).toString();
        entry.value = object.value(u"link"_s).toString();
        entry.app = object.value(u"openWith"_s).toString();
        if (!entry.name.isEmpty() && !entry.value.isEmpty()) {
            result.append(entry);
        }
    }
    return result;
}

} // namespace daylayer::core
