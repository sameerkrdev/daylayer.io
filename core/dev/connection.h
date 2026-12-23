// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/dev/table.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// A database or queue the user has set up. The password is not in it: it is in the keyring.
struct DataConnection {
    QString id{};
    QString name{};
    QString kind{}; // One of dataKinds().
    QString host = QStringLiteral("localhost");
    int port = 0; // 0 for the usual one.
    QString user{};
    QString database{};  // For Redis its number.
    QString file{};      // Of SQLite.
    QString container{}; // Of Docker, in which the client programs of MongoDB and Kafka run.
    bool encrypted = false;
    bool readOnly = false; // Against mistakes, for the SQL kinds.
};

// "postgres", "mysql", "sqlite", "clickhouse", "redis", "mongodb" and "kafka".
[[nodiscard]] const QStringList& dataKinds();
[[nodiscard]] bool isSql(const QString& kind);
[[nodiscard]] int usualPort(const QString& kind);
// What is not possible is put right; the kind is empty if there is no such.
[[nodiscard]] DataConnection dataConnection(const QJsonObject& json);
[[nodiscard]] QJsonObject connectionJson(const DataConnection& connection);
// Reads an address such as postgres://user:password@host:5432/name. The kind is empty if it is
// none.
[[nodiscard]] DataConnection connectionFromUrl(const QString& text, QString& password);
// The address for mongosh.
[[nodiscard]] QString mongoUrl(const DataConnection& connection, const QString& password);

// The parts of a name, such as schema and table, quoted for that kind of SQL.
[[nodiscard]] QString quotedName(const QString& kind, const QStringList& parts);
// The question that lists tables as {schema, name, type, rows}; the schema may be empty.
[[nodiscard]] QString tablesQuery(const QString& kind);
// The first rows of a table, and how it is made.
[[nodiscard]] QString rowsQuery(const QString& kind, const QStringList& parts);
[[nodiscard]] QString structureQuery(const QString& kind, const QStringList& parts);
// What the server is doing now; empty for SQLite.
[[nodiscard]] QString activityQuery(const QString& kind);

// A script for mongosh that prints the answer to `query` as JSON, 1000 documents at most.
[[nodiscard]] QString mongoScript(const QString& query);

// A message of kafka-console-consumer with the properties kafkaProperties().
[[nodiscard]] QStringList kafkaProperties();
[[nodiscard]] Table kafkaMessages(const QString& text);
// What kafka-consumer-groups and kafka-topics say with --describe.
[[nodiscard]] Table kafkaGroups(const QString& text);
[[nodiscard]] Table kafkaPartitions(const QString& text);
// Where each partition of `topic` ends, from what kafka-get-offsets wrote: "topic:0:42".
struct KafkaEnd {
    int partition = 0;
    qint64 offset = 0;
};
[[nodiscard]] QList<KafkaEnd> kafkaEnds(const QString& text, const QString& topic);

} // namespace daylayer::core
