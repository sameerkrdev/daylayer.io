// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dev/table.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

QString jsonText(const QJsonValue& value) {
    switch (value.type()) {
    case QJsonValue::String: {
        const QString text = value.toString();
        return text.isNull() ? u""_s : text;
    }
    case QJsonValue::Bool:
        return value.toBool() ? u"true"_s : u"false"_s;
    case QJsonValue::Double:
        return value.toVariant().toString(); // Whole numbers of 64 bits stay exact.
    case QJsonValue::Object:
        return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
    case QJsonValue::Array:
        return QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
    default:
        return {};
    }
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one kind of letter after the other.
QString tidiedJson(const QString& json) {
    // Not through Qt's JSON, which would sort the names and round the numbers.
    QString result;
    int depth = 0;
    bool quoted = false;
    if (QJsonDocument::fromJson(json.toUtf8()).isNull()) {
        return json;
    }
    const auto line = [&] { result += u'\n' + QString(2LL * depth, u' '); };
    for (qsizetype i = 0; i < json.size(); ++i) {
        const QChar letter = json.at(i);
        if (quoted) {
            result += letter;
            if (letter == u'\\' && i + 1 < json.size()) {
                result += json.at(++i);
            } else if (letter == u'"') {
                quoted = false;
            }
        } else if (letter == u'"') {
            quoted = true;
            result += letter;
        } else if (letter == u'{' || letter == u'[') {
            qsizetype next = i + 1;
            while (next < json.size() && json.at(next).isSpace()) {
                ++next;
            }
            result += letter;
            if (next < json.size() && (json.at(next) == u'}' || json.at(next) == u']')) {
                result += json.at(next); // Nothing in it.
                i = next;
            } else {
                ++depth;
                line();
            }
        } else if (letter == u'}' || letter == u']') {
            --depth;
            line();
            result += letter;
        } else if (letter == u',') {
            result += letter;
            line();
        } else if (letter == u':') {
            result += u": "_s;
        } else if (!letter.isSpace()) {
            result += letter;
        }
    }
    return result;
}

Table jsonTable(const QJsonValue& value) {
    const QJsonArray list = value.isArray() ? value.toArray() : QJsonArray{value};
    Table table;
    QHash<QString, qsizetype> places;
    const auto put = [&](QStringList& row, const QString& key, const QJsonValue& cell) {
        auto place = places.constFind(key);
        if (place == places.cend()) {
            place = places.insert(key, table.columns.size());
            table.columns << key;
        }
        while (row.size() <= *place) {
            row << QString();
        }
        row[*place] = jsonText(cell);
    };
    for (const QJsonValue item : list) {
        QStringList row;
        if (item.isObject()) {
            const QJsonObject object = item.toObject();
            // Qt sorts the keys; the one that names it goes first.
            for (const QString& name : {u"_id"_s, u"id"_s}) {
                if (object.contains(name)) {
                    put(row, name, object.value(name));
                }
            }
            for (auto it = object.begin(); it != object.end(); ++it) {
                put(row, it.key(), it.value());
            }
        } else if (!item.isUndefined()) {
            put(row, u"value"_s, item);
        }
        table.rows << row;
    }
    for (QStringList& row : table.rows) {
        row.resize(table.columns.size());
    }
    return table;
}

Table jsonLines(const QByteArray& text, const QStringList& keys) {
    Table table{.columns = keys, .rows = {}};
    for (const QByteArray& line : text.split('\n')) {
        const QJsonObject object = QJsonDocument::fromJson(line).object();
        if (object.isEmpty()) {
            continue;
        }
        QStringList row;
        for (const QString& key : keys) {
            row << jsonText(object.value(key));
        }
        table.rows << row;
    }
    return table;
}

Table clickHouseTable(const QByteArray& json) {
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    Table table;
    for (const QJsonValue column : root.value(u"meta").toArray()) {
        table.columns << column[u"name"].toString();
    }
    for (const QJsonValue line : root.value(u"data").toArray()) {
        QStringList row;
        for (const QJsonValue cell : line.toArray()) {
            row << jsonText(cell);
        }
        row.resize(table.columns.size());
        table.rows << row;
    }
    return table;
}

Table columnsTable(const QString& text) {
    const QStringList lines = text.split(u'\n', Qt::SkipEmptyParts);
    if (lines.isEmpty()) {
        return {};
    }
    // Two spaces end a heading; one may be in it.
    static const QRegularExpression heading(uR"(\S+(?: \S+)*)"_s);
    Table table;
    QList<qsizetype> starts;
    for (const QRegularExpressionMatch& match : heading.globalMatch(lines.constFirst())) {
        table.columns << match.captured();
        starts << match.capturedStart();
    }
    for (const QString& line : lines.sliced(1)) {
        QStringList row;
        for (qsizetype i = 0; i < starts.size(); ++i) {
            const qsizetype end = i + 1 < starts.size() ? starts.at(i + 1) : line.size();
            row << line.mid(starts.at(i), end - starts.at(i)).trimmed();
        }
        table.rows << row;
    }
    return table;
}

QString toCsv(const Table& table) {
    const auto line = [](const QStringList& cells) {
        QStringList parts;
        for (QString cell : cells) {
            static const QRegularExpression formula(
                uR"(^[=@\t\r]|^[+-](?![\d.]+(?:[eE][+-]?\d+)?$))"_s);
            if (formula.match(cell).hasMatch()) {
                cell.prepend(u'\'');
            }
            if (cell.contains(u'"') || cell.contains(u',') || cell.contains(u'\n') ||
                cell.contains(u'\r')) {
                cell = u'"' + cell.replace(u'"', u"\"\""_s) + u'"';
            }
            parts << cell;
        }
        return parts.join(u',') + u"\r\n"_s;
    };
    QString result = line(table.columns);
    for (const QStringList& row : table.rows) {
        result += line(row);
    }
    return result;
}

} // namespace daylayer::core
