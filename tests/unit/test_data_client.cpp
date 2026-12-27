// SPDX-License-Identifier: GPL-3.0-or-later
// SQLite is always asked. The servers only with DAYLAYER_TEST_SERVERS set to a list of
// kind=address and, after a space, the container, for MongoDB and Kafka; see the test's data.
#include "core/dev/connection.h"
#include "dev/data_client.h"
#include "dev/table_rows.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <optional>

using namespace Qt::StringLiterals;
using namespace daylayer;
using app::DataAnswer;

namespace {

DataAnswer ask(const core::DataConnection& connection, const QString& password,
               const QString& query) {
    app::DataClient client;
    std::optional<DataAnswer> result;
    client.ask(connection, password, query, [&](const DataAnswer& answer) { result = answer; });
    if (!QTest::qWaitFor([&] { return result.has_value(); }, 60'000)) {
        return {.problem = u"no answer"_s};
    }
    return *result;
}

} // namespace

class TestDataClient : public QObject {
    Q_OBJECT

private slots:
    void asksSqlite() {
        const QTemporaryDir folder;
        core::DataConnection connection{.kind = u"sqlite"_s, .file = folder.filePath(u"a.db"_s)};
        QVERIFY(ask(connection, {}, u"SELECT 1"_s).problem.contains(u"no file"));
        QVERIFY(!QFile::exists(connection.file));
        QFile file(connection.file);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        const auto run = [&](const QString& query) { return ask(connection, {}, query); };
        QCOMPARE(run(u"CREATE TABLE \"a'b\" (n INTEGER, t TEXT, b BLOB)"_s).problem, QString());
        const DataAnswer changed =
            run(u"INSERT INTO \"a'b\" VALUES (1, NULL, x'00ff'), (9007199254740993, '', 'x')"_s);
        QCOMPARE(changed.problem, QString());
        QVERIFY(changed.note.startsWith(u'2'));
        const DataAnswer tables = run(core::tablesQuery(u"sqlite"_s));
        QCOMPARE(tables.table.rows.size(), 1);
        const QStringList names{QString(), tables.table.rows.at(0).at(1)};
        const core::Table rows = run(core::rowsQuery(u"sqlite"_s, names)).table;
        QCOMPARE(rows.columns, QStringList({u"n"_s, u"t"_s, u"b"_s}));
        QVERIFY(rows.rows.at(0).at(1).isNull());
        QCOMPARE(rows.rows.at(0).at(2), u"0x00ff"_s);
        QCOMPARE(rows.rows.at(1).at(0), u"9007199254740993"_s);
        QVERIFY(!rows.rows.at(1).at(1).isNull());
        QCOMPARE(run(core::structureQuery(u"sqlite"_s, names)).table.rows.size(), 3);
        QVERIFY(!run(u"SELEC"_s).problem.isEmpty());
        const DataAnswer many = run(u"WITH RECURSIVE c(x) AS (SELECT 1 UNION ALL SELECT x+1 FROM c "
                                    "WHERE x<5000) SELECT x FROM c"_s);
        QCOMPARE(many.table.rows.size(), 1000);
        QVERIFY(many.cut);
        connection.readOnly = true;
        QVERIFY(!run(u"DELETE FROM \"a'b\""_s).problem.isEmpty());
        QCOMPARE(run(core::rowsQuery(u"sqlite"_s, names)).table.rows.size(), 2);
    }

    void stops() {
        app::DataClient client;
        bool answered = false;
        client.ask({.kind = u"redis"_s, .host = u"192.0.2.1"_s, .port = 6379}, {}, u"PING"_s,
                   [&](const DataAnswer&) { answered = true; });
        QVERIFY(client.isBusy());
        client.stop();
        QVERIFY(!client.isBusy());
        QTest::qWait(50);
        QVERIFY(!answered);
        QVERIFY(!ask({.kind = u"redis"_s}, {}, u"MONITOR"_s).problem.isEmpty());
        QVERIFY(!ask({.kind = u"mongodb"_s, .container = u"--privileged"_s}, {}, u"1"_s)
                     .problem.isEmpty());
        QVERIFY(!ask({.kind = u"kafka"_s, .container = u"x"_s}, {}, u"read --help"_s)
                     .problem.isEmpty());
    }

    void laysRowsOut() {
        app::TableRows rows;
        const QAbstractItemModelTester tester(&rows);
        const QSignalSpy resets(&rows, &QAbstractItemModel::modelReset);
        rows.show({.columns = {u"n"_s, u"t"_s},
                   .rows = {{u"10"_s, u"b"_s}, {u"9"_s, u"A"_s}, {u"x"_s, QString()}}});
        rows.sortWith(0);
        QCOMPARE(rows.at(0, 0), u"9"_s);
        rows.sortWith(0);
        QCOMPARE(rows.at(2, 0), u"9"_s);
        rows.setSearch(u"a"_s);
        QCOMPARE(rows.count(), 1);
        // Read again: the search and the order stay, and nothing starts anew.
        rows.show(
            {.columns = {u"n"_s, u"t"_s}, .rows = {{u"1"_s, u"a"_s}, {u"2"_s, u"aa"_s}, {u"3"_s}}});
        QCOMPARE(rows.count(), 2);
        QCOMPARE(rows.at(0, 0), u"2"_s);
        QCOMPARE(resets.count(), 1);
        rows.setSearch({});
        QCOMPARE(rows.all(), 3);
        rows.show({});
        QCOMPARE(rows.count(), 0);
        QCOMPARE(rows.at(0, 0), QString());
    }

    void asksServers_data() {
        QTest::addColumn<QString>("address");
        QTest::addColumn<QString>("container");
        for (const QString& line :
             qEnvironmentVariable("DAYLAYER_TEST_SERVERS").split(u'\n', Qt::SkipEmptyParts)) {
            QTest::newRow(qPrintable(line.section(u':', 0, 0)))
                << line.section(u' ', 0, 0) << line.section(u' ', 1);
        }
        if (qEnvironmentVariableIsEmpty("DAYLAYER_TEST_SERVERS")) {
            QTest::newRow("none") << QString() << QString();
        }
    }
    void asksServers() {
        QFETCH(const QString, address);
        QFETCH(const QString, container);
        if (address.isEmpty()) {
            QSKIP("DAYLAYER_TEST_SERVERS is not set");
        }
        QString password;
        core::DataConnection connection = core::connectionFromUrl(address, password);
        if (connection.kind.isEmpty()) {
            connection = {.kind = u"kafka"_s, .port = 9092};
        }
        connection.container = container;
        const QString& kind = connection.kind;
        const auto run = [&](const QString& query) {
            const DataAnswer answer = ask(connection, password, query);
            if (!answer.problem.isEmpty()) {
                qWarning().noquote() << query.left(60) << "->" << answer.problem;
            }
            return answer;
        };
        if (core::isSql(kind)) {
            const QStringList names{kind == u"postgres" ? u"public"_s : connection.database,
                                    u"odd \"`'\\ name"_s};
            const QString name = core::quotedName(kind, names);
            run(u"DROP TABLE IF EXISTS "_s + name);
            QCOMPARE(
                run(u"CREATE TABLE %1 (n %2, t %3)%4"_s.arg(
                        name, kind == u"clickhouse" ? u"Int64"_s : u"BIGINT"_s,
                        kind == u"clickhouse" ? u"Nullable(String)"_s : u"TEXT"_s,
                        kind == u"clickhouse" ? u" ENGINE = MergeTree ORDER BY n"_s : QString()))
                    .problem,
                QString());
            QCOMPARE(run(u"INSERT INTO %1 VALUES (9007199254740993, NULL), (2, 'ä')"_s.arg(name))
                         .problem,
                     QString());
            const core::Table tables = run(core::tablesQuery(kind)).table;
            QVERIFY(std::ranges::any_of(tables.rows, [&](const QStringList& row) {
                return row.at(0) == names.at(0) && row.at(1) == names.at(1);
            }));
            const core::Table rows = run(core::rowsQuery(kind, names)).table;
            QCOMPARE(rows.rows.size(), 2);
            QVERIFY(rows.rows.contains(QStringList({u"2"_s, u"ä"_s})));
            QVERIFY(rows.rows.contains(QStringList({u"9007199254740993"_s, QString()})));
            QCOMPARE(run(core::structureQuery(kind, names)).table.rows.size(), 2);
            QCOMPARE(run(core::activityQuery(kind)).problem, QString());
            if (kind != u"clickhouse") {
                app::DataClient slow;
                const bool mysql = kind == u"mysql";
                slow.ask(connection, password,
                         mysql ? u"SELECT SLEEP(31)"_s : u"SELECT pg_sleep(31)"_s,
                         [](const DataAnswer&) {});
                const QString left =
                    mysql ? u"SELECT count(*) FROM information_schema.processlist WHERE info LIKE "
                            "'%(31)' AND id <> CONNECTION_ID()"_s
                          : u"SELECT count(*) FROM pg_stat_activity WHERE query LIKE '%(31)' AND "
                            "state = 'active' AND pid <> pg_backend_pid()"_s;
                const auto running = [&] { return run(left).table.rows.value(0).value(0); };
                QTRY_COMPARE(running(), u"1"_s);
                slow.stop();
                QTRY_COMPARE(running(), u"0"_s);
            }
            connection.readOnly = true;
            QVERIFY(!ask(connection, password, u"INSERT INTO %1 VALUES (3, '')"_s.arg(name))
                         .problem.isEmpty());
            QCOMPARE(run(core::rowsQuery(kind, names)).table.rows.size(), 2);
        } else if (kind == u"redis") {
            QCOMPARE(run(u"DEL h\nHSET h a 1 b \"two words\"\nHGETALL h"_s).table.rows,
                     QList<QStringList>({{u"a"_s, u"1"_s}, {u"b"_s, u"two words"_s}}));
            QCOMPARE(run(u"SCAN 0 COUNT 1000"_s).table.rows.at(0).at(1), u"h"_s);
            QVERIFY(run(u"INFO"_s).table.rows.size() > 50);
            QVERIFY(!ask(connection, password, u"NOPE"_s).problem.isEmpty());
        } else if (kind == u"mongodb") {
            run(u"db.things.drop()"_s);
            QCOMPARE(run(u"db.things.insertMany([{a: 1}, {b: {c: 'x'}}])"_s).problem, QString());
            const core::Table found =
                run(u"db.getCollection(\"things\").find().limit(200);"_s).table;
            QCOMPARE(found.rows.size(), 2);
            QCOMPARE(found.columns, QStringList({u"_id"_s, u"a"_s, u"b"_s}));
            QCOMPARE(run(u"db.getCollectionInfos({}, {nameOnly: true})"_s).table.rows.size(), 1);
            QCOMPARE(run(u"db.things.countDocuments()"_s).table.rows.at(0).at(0), u"2"_s);
            QCOMPARE(run(core::activityQuery(kind)).problem, QString());
        } else {
            const core::Table topics = run(u"topics"_s).table;
            QVERIFY(topics.rows.contains(QStringList{u"t.one"_s}));
            QCOMPARE(run(u"describe t.one"_s).table.rows.size(), 2);
            const core::Table messages = run(u"read t.one 10"_s).table;
            QCOMPARE(messages.rows.size(), 5);
            QVERIFY(std::ranges::any_of(messages.rows, [](const QStringList& row) {
                return row.at(3) == u"k3" && row.at(4) == u"value 3";
            }));
            QCOMPARE(run(u"groups"_s).problem, QString());
        }
        const DataAnswer wrong =
            ask(connection, u"wrong"_s, kind == u"redis" ? u"PING"_s : u"topics"_s);
        QVERIFY(kind == u"kafka" || !wrong.problem.isEmpty());
        qInfo().noquote() << "with a wrong password:" << wrong.problem.left(150);
    }
};

QTEST_GUILESS_MAIN(TestDataClient)
#include "test_data_client.moc"
