// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dev/connection.h"

#include <QDateTime>
#include <QHash>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr int kRows = 1000;

// A text in SQL. ClickHouse and MySQL read a backslash too.
QString literal(const QString& kind, QString text) {
    if (kind == u"clickhouse" || kind == u"mysql") {
        text.replace(u'\\', u"\\\\"_s);
    }
    return u'\'' + text.replace(u'\'', u"''"_s) + u'\'';
}

} // namespace

const QStringList& dataKinds() {
    static const QStringList kinds{u"postgres"_s, u"mysql"_s,   u"sqlite"_s, u"clickhouse"_s,
                                   u"redis"_s,    u"mongodb"_s, u"kafka"_s};
    return kinds;
}

bool isSql(const QString& kind) {
    return kind == u"postgres" || kind == u"mysql" || kind == u"sqlite" || kind == u"clickhouse";
}

int usualPort(const QString& kind) {
    static const QHash<QString, int> ports{{u"postgres"_s, 5432},   {u"mysql"_s, 3306},
                                           {u"clickhouse"_s, 8123}, {u"redis"_s, 6379},
                                           {u"mongodb"_s, 27017},   {u"kafka"_s, 9092}};
    return ports.value(kind);
}

DataConnection dataConnection(const QJsonObject& json) {
    const auto text = [&json](const char* key) {
        return json.value(QLatin1StringView(key)).toString().trimmed();
    };
    DataConnection connection;
    connection.id = text("id");
    connection.name = text("name");
    connection.kind = dataKinds().contains(text("kind")) ? text("kind") : QString();
    connection.host = text("host").isEmpty() ? u"localhost"_s : text("host");
    connection.port = json.value(u"port").toInt();
    if (connection.port <= 0 || connection.port > 65535) {
        connection.port = usualPort(connection.kind);
    }
    connection.user = text("user");
    connection.database = text("database");
    connection.file = text("file");
    connection.container = text("container");
    connection.encrypted = json.value(u"encrypted").toBool();
    connection.readOnly = json.value(u"readOnly").toBool();
    return connection;
}

QJsonObject connectionJson(const DataConnection& connection) {
    return {{u"id"_s, connection.id},
            {u"name"_s, connection.name},
            {u"kind"_s, connection.kind},
            {u"host"_s, connection.host},
            {u"port"_s, connection.port},
            {u"user"_s, connection.user},
            {u"database"_s, connection.database},
            {u"file"_s, connection.file},
            {u"container"_s, connection.container},
            {u"encrypted"_s, connection.encrypted},
            {u"readOnly"_s, connection.readOnly}};
}

DataConnection connectionFromUrl(const QString& text, QString& password) {
    const QUrl url(text.trimmed());
    static const QHash<QString, QString> schemes{
        {u"postgres"_s, u"postgres"_s},     {u"postgresql"_s, u"postgres"_s},
        {u"mysql"_s, u"mysql"_s},           {u"mariadb"_s, u"mysql"_s},
        {u"redis"_s, u"redis"_s},           {u"rediss"_s, u"redis"_s},
        {u"mongodb"_s, u"mongodb"_s},       {u"clickhouse"_s, u"clickhouse"_s},
        {u"clickhouses"_s, u"clickhouse"_s}};
    DataConnection connection;
    if (!url.isValid() || url.host().isEmpty() || !schemes.contains(url.scheme())) {
        return connection;
    }
    connection.kind = schemes.value(url.scheme());
    connection.host = url.host();
    connection.port = url.port(usualPort(connection.kind));
    connection.user = url.userName(QUrl::FullyDecoded);
    password = url.password(QUrl::FullyDecoded);
    connection.database = url.path(QUrl::FullyDecoded).sliced(url.path().isEmpty() ? 0 : 1);
    const QUrlQuery query(url);
    const QString ssl = query.queryItemValue(u"sslmode"_s);
    connection.encrypted = url.scheme() == u"rediss" || url.scheme() == u"clickhouses" ||
                           ssl == u"require" || ssl.startsWith(u"verify") ||
                           query.queryItemValue(u"tls"_s) == u"true";
    return connection;
}

QString mongoUrl(const DataConnection& connection, const QString& password) {
    QUrl url;
    url.setScheme(u"mongodb"_s);
    url.setHost(connection.host);
    url.setPort(connection.port);
    url.setPath(u'/' + connection.database);
    QUrlQuery query;
    query.addQueryItem(u"serverSelectionTimeoutMS"_s, u"8000"_s);
    if (!connection.user.isEmpty()) {
        url.setUserName(connection.user, QUrl::DecodedMode);
        url.setPassword(password, QUrl::DecodedMode);
        query.addQueryItem(u"authSource"_s, u"admin"_s);
    }
    if (connection.encrypted) {
        query.addQueryItem(u"tls"_s, u"true"_s);
    }
    url.setQuery(query);
    return url.toString(QUrl::FullyEncoded);
}

QString quotedName(const QString& kind, const QStringList& parts) {
    QStringList quoted;
    for (QString part : parts) {
        if (part.isEmpty()) {
            continue;
        }
        if (kind == u"clickhouse") {
            quoted << u'`' + part.replace(u'\\', u"\\\\"_s).replace(u'`', u"\\`"_s) + u'`';
        } else if (kind == u"mysql") {
            quoted << u'`' + part.replace(u'`', u"``"_s) + u'`';
        } else {
            quoted << u'"' + part.replace(u'"', u"\"\""_s) + u'"';
        }
    }
    return quoted.join(u'.');
}

QString tablesQuery(const QString& kind) {
    if (kind == u"postgres") {
        return u"SELECT n.nspname, c.relname, CASE c.relkind WHEN 'v' THEN 'view' WHEN 'm' THEN "
               "'materialized view' WHEN 'f' THEN 'foreign table' ELSE 'table' END, "
               "CASE WHEN c.reltuples < 0 THEN NULL ELSE c.reltuples::bigint END "
               "FROM pg_catalog.pg_class c JOIN pg_catalog.pg_namespace n ON n.oid = "
               "c.relnamespace WHERE c.relkind IN ('r','p','v','m','f') AND n.nspname NOT LIKE "
               "'pg\\_%' AND n.nspname <> 'information_schema' ORDER BY 1, 2"_s;
    }
    if (kind == u"mysql") {
        return u"SELECT table_schema, table_name, CASE table_type WHEN 'VIEW' THEN 'view' ELSE "
               "'table' END, table_rows FROM information_schema.tables WHERE table_schema NOT IN "
               "('information_schema','mysql','performance_schema','sys') ORDER BY 1, 2"_s;
    }
    if (kind == u"clickhouse") {
        return u"SELECT database, name, engine, total_rows FROM system.tables WHERE database NOT "
               u"IN "
               "('system','information_schema','INFORMATION_SCHEMA') ORDER BY 1, 2"_s;
    }
    return u"SELECT '', name, type, NULL FROM sqlite_master WHERE type IN ('table','view') AND "
           "name NOT LIKE 'sqlite\\_%' ESCAPE '\\' ORDER BY name"_s;
}

QString rowsQuery(const QString& kind, const QStringList& parts) {
    return u"SELECT * FROM %1 LIMIT 200"_s.arg(quotedName(kind, parts));
}

QString structureQuery(const QString& kind, const QStringList& parts) {
    if (kind == u"mysql") {
        return u"SHOW FULL COLUMNS FROM "_s + quotedName(kind, parts);
    }
    if (kind == u"clickhouse") {
        return u"DESCRIBE TABLE "_s + quotedName(kind, parts);
    }
    if (kind == u"sqlite") {
        return u"SELECT name, type, \"notnull\", dflt_value, pk FROM pragma_table_info(%1)"_s.arg(
            literal(kind, parts.value(1)));
    }
    return u"SELECT column_name, data_type, is_nullable, column_default FROM "
           "information_schema.columns WHERE table_schema = %1 AND table_name = %2 ORDER BY "
           "ordinal_position"_s.arg(literal(kind, parts.value(0)), literal(kind, parts.value(1)));
}

QString activityQuery(const QString& kind) {
    static const QHash<QString, QString> queries{
        {u"postgres"_s,
         u"SELECT pid, usename AS user, datname AS database, state, wait_event_type AS waits_for, "
         "now() - query_start AS runs_for, query FROM pg_stat_activity WHERE pid <> "
         "pg_backend_pid() AND backend_type = 'client backend' ORDER BY query_start"_s},
        {u"mysql"_s, u"SHOW FULL PROCESSLIST"_s},
        {u"clickhouse"_s, u"SELECT query_id, user, elapsed, read_rows, "
                          "formatReadableSize(memory_usage) AS memory, query FROM "
                          "system.processes ORDER BY elapsed DESC"_s},
        {u"redis"_s, u"INFO"_s},
        {u"mongodb"_s, u"db.currentOp().inprog"_s},
    };
    return queries.value(kind);
}

QString mongoScript(const QString& query) {
    QString asked = query.trimmed();
    while (asked.endsWith(u';')) {
        asked.chop(1);
    }
    return u"db = connect(process.env.DAYLAYER_MONGO);\n"
           "const daylayerAnswer = (%1\n);\n"
           "let daylayerRows = daylayerAnswer;\n"
           "if (daylayerAnswer && typeof daylayerAnswer.hasNext === 'function') {\n"
           "  daylayerRows = [];\n"
           "  while (daylayerRows.length < %2 && daylayerAnswer.hasNext())\n"
           "    daylayerRows.push(daylayerAnswer.next());\n"
           "}\n"
           "print('DAYLAYER' + EJSON.stringify(daylayerRows === undefined ? null : "
           "daylayerRows));"_s.arg(
               asked, QString::number(kRows)); // At once: the query may have a %2 of its own.
}

QStringList kafkaProperties() {
    QStringList arguments;
    for (const QString& name : {u"timestamp"_s, u"partition"_s, u"offset"_s, u"key"_s}) {
        arguments << u"--property"_s << u"print.%1=true"_s.arg(name);
    }
    return arguments;
}

Table kafkaMessages(const QString& text) {
    // CreateTime:1700000000000 TAB Partition:0 TAB Offset:5 TAB key TAB value
    Table table{.columns = {u"time"_s, u"partition"_s, u"offset"_s, u"key"_s, u"value"_s},
                .rows = {}};
    for (const QString& line : text.split(u'\n')) {
        const QStringList parts = line.split(u'\t');
        const bool begins = parts.size() >= 5 && parts.at(1).startsWith(u"Partition:") &&
                            parts.at(2).startsWith(u"Offset:");
        if (!begins) { // A value of several lines goes on.
            if (!table.rows.isEmpty() && !line.isEmpty()) {
                table.rows.last().last() += u'\n' + line;
            }
            continue;
        }
        const qint64 time = parts.at(0).section(u':', 1).toLongLong();
        table.rows << QStringList{
            QDateTime::fromMSecsSinceEpoch(time).toString(u"yyyy-MM-dd HH:mm:ss.zzz"_s),
            parts.at(1).section(u':', 1), parts.at(2).section(u':', 1),
            parts.at(3) == u"null" ? QString() : parts.at(3), parts.sliced(4).join(u'\t')};
    }
    return table;
}

Table kafkaGroups(const QString& text) {
    // Each group has a heading of its own, and its columns are as wide as they need to be. No name
    // in it has a space.
    Table table;
    for (const QString& line : text.split(u'\n', Qt::SkipEmptyParts)) {
        QStringList words = line.simplified().split(u' ');
        if (words.constFirst() == u"GROUP") {
            table.columns = words;
        } else if (!table.columns.isEmpty() && words.size() == table.columns.size()) {
            std::ranges::replace(words, u"-"_s, QString());
            table.rows << words;
        }
    }
    return table;
}

Table kafkaPartitions(const QString& text) {
    // TAB Topic: a TAB Partition: 0 TAB Leader: 1 ...
    Table table;
    for (const QString& line : text.split(u'\n', Qt::SkipEmptyParts)) {
        if (!line.startsWith(u'\t')) {
            continue; // About the topic as a whole.
        }
        QStringList row;
        QStringList columns;
        for (const QString& part : line.split(u'\t', Qt::SkipEmptyParts)) {
            columns << part.section(u':', 0, 0).trimmed();
            row << part.section(u':', 1).trimmed();
        }
        if (table.columns.isEmpty()) {
            table.columns = columns;
        }
        row.resize(table.columns.size());
        table.rows << row;
    }
    return table;
}

QList<KafkaEnd> kafkaEnds(const QString& text, const QString& topic) {
    QList<KafkaEnd> ends;
    for (const QString& line : text.split(u'\n', Qt::SkipEmptyParts)) {
        bool partition = false;
        bool offset = false;
        const KafkaEnd end{.partition = line.section(u':', -2, -2).toInt(&partition),
                           .offset = line.section(u':', -1).trimmed().toLongLong(&offset)};
        if (partition && offset && line.section(u':', 0, -3) == topic) {
            ends << end;
        }
    }
    return ends;
}

} // namespace daylayer::core
