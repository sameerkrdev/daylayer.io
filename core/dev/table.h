// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// What a database or a program answered, as rows of text. A null QString is a value that is not
// there; an empty one is an empty text.
struct Table {
    QStringList columns;
    QList<QStringList> rows;
};

// One value as text; objects and lists as compact JSON.
[[nodiscard]] QString jsonText(const QJsonValue& value);
// JSON with its lines set out; the same text if it is none.
[[nodiscard]] QString tidiedJson(const QString& json);
// A list of objects, whose keys become the columns in the order in which they first come; other
// values go to a column "value".
[[nodiscard]] Table jsonTable(const QJsonValue& value);
// One JSON object on each line, as Docker writes; only `keys`, in that order.
[[nodiscard]] Table jsonLines(const QByteArray& text, const QStringList& keys);
// What ClickHouse answers with FORMAT JSONCompact.
[[nodiscard]] Table clickHouseTable(const QByteArray& json);
// Columns under their headings, as kubectl writes them.
[[nodiscard]] Table columnsTable(const QString& text);
// For spreadsheets (RFC 4180). A text that would be a formula there gets a ' before it.
[[nodiscard]] QString toCsv(const Table& table);

} // namespace daylayer::core
