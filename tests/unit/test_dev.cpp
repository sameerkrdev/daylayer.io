// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dev/compare.h"
#include "core/dev/connection.h"
#include "core/dev/redis.h"
#include "core/dev/table.h"
#include "core/dev/web_request.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace daylayer::core;

class TestDev : public QObject {
    Q_OBJECT

private slots:
    void readsJson() {
        const Table table = jsonTable(
            QJsonDocument::fromJson(R"([{"b": 1, "_id": "x"}, {"a": {"c": [1]}, "b": null}, 7])")
                .array());
        QCOMPARE(table.columns, QStringList({u"_id"_s, u"b"_s, u"a"_s, u"value"_s}));
        QCOMPARE(table.rows.size(), 3);
        QCOMPARE(table.rows.at(0).at(0), u"x"_s);
        QVERIFY(table.rows.at(1).at(1).isNull());
        QCOMPARE(table.rows.at(1).at(2), u"{\"c\":[1]}"_s);
        QCOMPARE(table.rows.at(2).at(3), u"7"_s);
        // A whole number that a double cannot hold.
        QCOMPARE(jsonText(QJsonDocument::fromJson("[9007199254740993]").array().at(0)),
                 u"9007199254740993"_s);
        const Table lines = jsonLines("{\"ID\":\"a\",\"Names\":\"web\"}\nnoise\n{\"ID\":\"b\"}\n",
                                      {u"Names"_s, u"ID"_s});
        QCOMPARE(lines.rows, QList<QStringList>({{u"web"_s, u"a"_s}, {QString(), u"b"_s}}));
        const Table house = clickHouseTable(
            R"({"meta": [{"name": "n"}, {"name": "m"}], "data": [["1", null], [2, ""]]})");
        QCOMPARE(house.columns, QStringList({u"n"_s, u"m"_s}));
        QVERIFY(house.rows.at(0).at(1).isNull());
        QVERIFY(!house.rows.at(1).at(1).isNull());
    }

    void setsOutJson() {
        QCOMPARE(tidiedJson(u"{\"b\":[1.10,{}, [ ]],\"a\":\"x,\\\"{\"}"_s),
                 u"{\n  \"b\": [\n    1.10,\n    {},\n    []\n  ],\n  \"a\": \"x,\\\"{\"\n}"_s);
        QCOMPARE(tidiedJson(u"{no"_s), u"{no"_s);
    }

    void readsColumns() {
        const Table table =
            columnsTable(u"NAMESPACE   NAME    RESTARTS      NOMINATED NODE   READINESS GATES\n"
                         "default     web-1   2 (3d ago)    <none>           <none>\n"
                         "kube        x       0                              y\n"_s);
        QCOMPARE(table.columns, QStringList({u"NAMESPACE"_s, u"NAME"_s, u"RESTARTS"_s,
                                             u"NOMINATED NODE"_s, u"READINESS GATES"_s}));
        QCOMPARE(table.rows.at(0).at(2), u"2 (3d ago)"_s);
        QCOMPARE(table.rows.at(1).at(3), QString());
        QCOMPARE(table.rows.at(1).at(4), u"y"_s);
        QVERIFY(columnsTable({}).columns.isEmpty());
    }

    void writesCsv() {
        const Table table{.columns = {u"a"_s, u"b"_s},
                          .rows = {{u"x,\"y\""_s, u"-5"_s}, {u"=1+1"_s, u"-x"_s}}};
        QCOMPARE(toCsv(table), u"a,b\r\n\"x,\"\"y\"\"\",-5\r\n'=1+1,'-x\r\n"_s);
    }

    void talksRedis() {
        QCOMPARE(redisRequest({"GET", "a b"}), QByteArray("*2\r\n$3\r\nGET\r\n$3\r\na b\r\n"));
        const QByteArray whole = "*3\r\n$1\r\na\r\n:5\r\n*2\r\n$-1\r\n+OK\r\n";
        RedisReply reply;
        for (qsizetype size = 0; size < whole.size(); ++size) { // It comes in pieces.
            qsizetype at = 0;
            QVERIFY(readRedis(whole.first(size), at, reply) == RedisRead::More);
            QCOMPARE(at, 0);
        }
        qsizetype at = 0;
        QVERIFY(readRedis(whole + "+more", at, reply) == RedisRead::Done);
        QCOMPARE(at, whole.size());
        QCOMPARE(reply.items.size(), 3);
        const Table table = redisTable({u"KEYS"_s, u"*"_s}, reply);
        QCOMPARE(table.rows.at(1).at(1), u"5"_s);
        QCOMPARE(table.rows.at(2).at(1), u"[, OK]"_s);
        for (const QByteArray& odd :
             {QByteArray("\r\n"), QByteArray("?1\r\n"), QByteArray("$x\r\n"), QByteArray("$-5\r\n"),
              QByteArray("$99999999999\r\n"), QByteArray("*1\r\n").repeated(50)}) {
            at = 0;
            QVERIFY(readRedis(odd, at, reply) == RedisRead::Broken);
        }
        QCOMPARE(redisWords(u"SET \"a b\" 'c\"d' \"\" e\\n"_s),
                 QStringList({u"SET"_s, u"a b"_s, u"c\"d"_s, u""_s, u"e\\n"_s}));
        QVERIFY(redisWords(u"GET \"a"_s).isEmpty());
        QVERIFY(isEndless(u"monitor"_s) && !isEndless(u"get"_s));
        const RedisReply pairs{
            .kind = RedisReply::Kind::List,
            .text = {},
            .items = {{.kind = RedisReply::Kind::Text, .text = u"f"_s, .items = {}},
                      {.kind = RedisReply::Kind::Text, .text = u"v"_s, .items = {}}}};
        QCOMPARE(redisTable({u"hgetall"_s, u"k"_s}, pairs).rows,
                 QList<QStringList>({{u"f"_s, u"v"_s}}));
    }

    void readsAddresses() {
        QString password;
        const DataConnection one = connectionFromUrl(
            u"postgresql://me:p%40ss@db.example.org:6543/shop?sslmode=require"_s, password);
        QCOMPARE(one.kind, u"postgres"_s);
        QCOMPARE(one.port, 6543);
        QCOMPARE(one.database, u"shop"_s);
        QCOMPARE(password, u"p@ss"_s);
        QVERIFY(one.encrypted);
        QCOMPARE(connectionFromUrl(u"redis://localhost"_s, password).port, 6379);
        QVERIFY(connectionFromUrl(u"https://example.org"_s, password).kind.isEmpty());
        QVERIFY(mongoScript(u"db.x.find({path: \"a%2Fb%1\"})"_s).contains(u"a%2Fb%1"));
        const QString mongo = mongoUrl(
            dataConnection({{u"kind"_s, u"mongodb"_s}, {u"user"_s, u"a@b"_s}, {u"port"_s, 99999}}),
            u"p/w"_s);
        QVERIFY2(mongo.startsWith(u"mongodb://a%40b:p%2Fw@localhost:27017/?"_s), qPrintable(mongo));
        QVERIFY(dataConnection({{u"kind"_s, u"odd"_s}}).kind.isEmpty());
        QVERIFY(!connectionJson(one).contains(u"password"));
    }

    void quotesNames() {
        const QStringList odd{u"s"_s, u"a\"`\\'b"_s};
        QCOMPARE(quotedName(u"postgres"_s, odd), u"\"s\".\"a\"\"`\\'b\""_s);
        QCOMPARE(quotedName(u"mysql"_s, odd), u"`s`.`a\"``\\'b`"_s);
        QCOMPARE(quotedName(u"clickhouse"_s, odd), u"`s`.`a\"\\`\\\\'b`"_s);
        QCOMPARE(quotedName(u"sqlite"_s, {QString(), u"t"_s}), u"\"t\""_s);
    }

    void readsKafka() {
        const Table table = kafkaMessages(
            u"CreateTime:1700000000000\tPartition:1\tOffset:5\tnull\t{\"a\":1}\n"
            "CreateTime:1700000000001\tPartition:1\tOffset:6\tk\ttwo\tparts\nand a line\n"
            "Processed a total of 2 messages\n"_s.section(u"Processed"_s, 0, 0));
        QCOMPARE(table.rows.size(), 2);
        QVERIFY(table.rows.at(0).at(3).isNull());
        QCOMPARE(table.rows.at(1).at(4), u"two\tparts\nand a line"_s);
        const QList<KafkaEnd> ends = kafkaEnds(u"a:0:42\na:1:0\nab:0:9\nnoise\n"_s, u"a"_s);
        QCOMPARE(ends.size(), 2);
        QCOMPARE(ends.at(0).offset, 42);
        const Table groups = kafkaGroups(
            u"\nConsumer group 'g' has no active members.\n\n"
            "GROUP TOPIC PARTITION CURRENT-OFFSET LOG-END-OFFSET LAG CONSUMER-ID HOST CLIENT-ID\n"
            "g     t     0         3              5              2   -           -    -\n"_s);
        QCOMPARE(groups.rows.size(), 1);
        QCOMPARE(groups.rows.at(0).at(5), u"2"_s);
        QVERIFY(groups.rows.at(0).at(6).isNull());
        const Table parts = kafkaPartitions(
            u"Topic: t\tTopicId: x\n\tTopic: t\tPartition: 0\tLeader: 1\tElr: \n"_s);
        QCOMPARE(parts.columns.at(1), u"Partition"_s);
        QCOMPARE(parts.rows.at(0).at(2), u"1"_s);
    }

    void compares() {
        const auto text = [](const QString& before, const QString& after) {
            QString result;
            for (const ComparedLine& line : compareLines(before, after)) {
                if (line.kind == ComparedLine::Kind::Same) {
                    result += u' ' + line.text;
                } else {
                    result += (line.kind == ComparedLine::Kind::Gone ? u'-' : u'+') + line.text;
                }
            }
            return result;
        };
        QCOMPARE(text(u"a\nb\nc\nd"_s, u"a\nx\nc\ny\nd"_s), u" a-b+x c+y d"_s);
        QCOMPARE(text(u"a\na"_s, u"a"_s), u" a-a"_s);
        QCOMPARE(text({}, {}), u" "_s);
        QCOMPARE(text(u"a"_s, u"b\na"_s), u"+b a"_s);
        const QString many = u"x\n"_s.repeated(4000);
        QCOMPARE(compareLines(u"q"_s + many + u"r"_s, many + u"s"_s).size(), 8002);
    }

    void fillsIn() {
        const QVariantMap values{{u"host"_s, u"{{x}}"_s}, {u"x"_s, u"1"_s}};
        QCOMPARE(filledIn(u"a {{ host }}/{{x}} {{no}}"_s, values), u"a {{x}}/1 {{no}}"_s);
        QCOMPARE(missingNames(u"{{no}} {{x}} {{no}}"_s, values), QStringList{u"no"_s});
    }

    void readsCurl() {
        QString secret;
        const QVariantMap request = requestFromCurl(
            u"curl 'https://example.org/a?b=1' \\\n -X PUT -H 'Content-Type: application/json' \\\n"
            " -H \"Authorization: Bearer abc\" --compressed --data-raw $'{\"a\":\"it\\'s\\n\"}' -o x"_s,
            secret);
        QCOMPARE(request.value(u"method"_s), u"PUT"_s);
        QCOMPARE(request.value(u"url"_s), u"https://example.org/a?b=1"_s);
        QCOMPARE(request.value(u"body"_s), u"{\"a\":\"it's\n\"}"_s);
        QCOMPARE(request.value(u"auth"_s), u"bearer"_s);
        QCOMPARE(secret, u"abc"_s);
        QCOMPARE(request.value(u"headers"_s).toList().size(), 1);
        QVERIFY(!curlOf(request).contains(u"abc"));

        const QVariantMap form =
            requestFromCurl(u"curl -d a=1 -d b=2 -u me:pw example.org"_s, secret);
        QCOMPARE(form.value(u"method"_s), u"POST"_s);
        QCOMPARE(form.value(u"body"_s), u"a=1&b=2"_s);
        QCOMPARE(form.value(u"url"_s), u"http://example.org"_s);
        QCOMPARE(form.value(u"user"_s), u"me"_s);
        QCOMPARE(secret, u"pw"_s);
        // And back again.
        const QVariantMap again = requestFromCurl(curlOf(form), secret);
        QCOMPARE(again.value(u"body"_s), form.value(u"body"_s));
        QCOMPARE(again.value(u"headers"_s), form.value(u"headers"_s));
        QVERIFY(requestFromCurl(u"rm -rf /"_s, secret).isEmpty());
        QVERIFY(requestFromCurl(u"curl"_s, secret).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestDev)
#include "test_dev.moc"
