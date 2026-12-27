// SPDX-License-Identifier: GPL-3.0-or-later
#include "dev/data_client.h"

#include "core/dev/redis.h"
#include "program_job.h"

#include <QFileInfo>
#include <QFuture>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPromise>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlDriver>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QSslSocket>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTimer>
#include <QUrlQuery>
#include <QUuid>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr qsizetype kMostRows = 1000;
constexpr qsizetype kMostBytes = 64LL * 1024 * 1024;
constexpr int kMostPartitions = 8; // Each starts a program of its own.
constexpr auto kPatience = 60s;

QString tr(const char* text) {
    return DataClient::tr(text);
}

// What a program complained about, without the pages around it.
QString lastLine(const ProgramResult& result) {
    for (const QByteArray& text : {result.error, result.output}) {
        const QStringList lines = QString::fromUtf8(text).split(u'\n', Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            if (line.contains(u"error"_s, Qt::CaseInsensitive) || line.contains(u"exception"_s)) {
                return line.trimmed();
            }
        }
        if (!lines.isEmpty()) {
            return lines.constLast().trimmed();
        }
    }
    return tr("The program stopped without a word.");
}

QString shown(const QVariant& value) {
    if (value.isNull()) {
        return {};
    }
    if (value.metaType() == QMetaType::fromType<QByteArray>()) {
        const QByteArray bytes = value.toByteArray();
        const QString text = QString::fromUtf8(bytes);
        return text.contains(QChar::ReplacementCharacter) || text.contains(QChar::Null)
                   ? u"0x"_s + QString::fromLatin1(
                                   bytes.first(std::min<qsizetype>(bytes.size(), 4096)).toHex())
                   : text;
    }
    const QString text = value.toString();
    return text.isNull() ? u""_s : text;
}

struct SqlKind {
    QString driver;
    QString package;
    QString options;
};

SqlKind sqlKind(const core::DataConnection& connection) {
    if (connection.kind == u"sqlite") {
        return {.driver = u"QSQLITE"_s,
                .package = u"libqt6sql6-sqlite"_s,
                .options = u"QSQLITE_BUSY_TIMEOUT=5000"_s +
                           (connection.readOnly ? u";QSQLITE_OPEN_READONLY"_s : QString())};
    }
    if (connection.kind == u"mysql") {
        return {.driver = u"QMYSQL"_s,
                .package = u"libqt6sql6-mysql"_s,
                .options = u"MYSQL_OPT_CONNECT_TIMEOUT=8;MYSQL_OPT_READ_TIMEOUT=60"_s +
                           (connection.encrypted ? u";MYSQL_OPT_SSL_MODE=SSL_MODE_REQUIRED"_s
                                                 : QString())};
    }
    return {.driver = u"QPSQL"_s,
            .package = u"libqt6sql6-psql"_s,
            .options = u"connect_timeout=8;options='-c statement_timeout=60000%1'%2"_s.arg(
                connection.readOnly ? u" -c default_transaction_read_only=on"_s : QString(),
                connection.encrypted ? u";sslmode=require"_s : QString())};
}

QString problemOf(const QSqlError& error) {
    const QString text = error.databaseText().trimmed();
    return text.isEmpty() ? error.driverText().trimmed() : text;
}

// A question to a server while it runs, for the thread that asks and the one that stops it.
struct SqlRun {
    std::atomic<qint64> session = 0; // The server's number for the connection; 0 when it has none.
    std::atomic<bool> stopped = false;
};

// Runs in a thread of its own.
// NOLINTNEXTLINE(readability-function-cognitive-complexity): one step after the other.
DataAnswer sqlAnswer(const core::DataConnection& connection, const QString& password,
                     const QString& question, SqlRun* run = nullptr) {
    const SqlKind kind = sqlKind(connection);
    if (!QSqlDatabase::isDriverAvailable(kind.driver)) {
        return {
            .problem =
                tr("Needs the package %1. In a terminal: sudo apt install %1").arg(kind.package)};
    }
    if (connection.kind == u"sqlite" && !QFileInfo(connection.file).isFile()) {
        return {.problem = tr("There is no file %1.").arg(connection.file)}; // It would make one.
    }
    DataAnswer answer;
    const QString name = QUuid::createUuid().toString();
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(kind.driver, name);
        database.setConnectOptions(kind.options);
        database.setNumericalPrecisionPolicy(QSql::HighPrecision);
        if (connection.kind == u"sqlite") {
            database.setDatabaseName(connection.file);
        } else {
            // "localhost" would mean a local socket to MySQL, which a container does not have.
            database.setHostName(connection.kind == u"mysql" && connection.host == u"localhost"
                                     ? u"127.0.0.1"_s
                                     : connection.host);
            database.setPort(connection.port);
            database.setUserName(connection.user);
            database.setPassword(password);
            database.setDatabaseName(connection.database);
        }
        if (!database.open()) {
            answer.problem = problemOf(database.lastError());
        } else {
            QSqlQuery query(database);
            query.setForwardOnly(true);
            if (run != nullptr && connection.kind != u"sqlite" &&
                query.exec(connection.kind == u"mysql" ? u"SELECT CONNECTION_ID()"_s
                                                       : u"SELECT pg_backend_pid()"_s) &&
                query.next()) {
                run->session = query.value(0).toLongLong();
                query.finish();
            }
            if (run != nullptr && run->stopped) {
                answer.problem = tr("Stopped");
            } else if (connection.kind == u"mysql" && connection.readOnly &&
                       !query.exec(u"SET SESSION TRANSACTION READ ONLY"_s)) {
                answer.problem = problemOf(query.lastError());
            } else if (query.exec(question)) {
                bool more = true;
                while (more) {
                    answer.table = {};
                    const QSqlRecord record = query.record();
                    for (int i = 0; i < record.count(); ++i) {
                        answer.table.columns << record.fieldName(i);
                    }
                    if (!query.isSelect()) {
                        answer.note =
                            tr("%1 rows changed").arg(std::max(0, query.numRowsAffected()));
                        more = query.nextResult();
                        continue;
                    }
                    answer.note.clear();
                    while (query.next()) {
                        if (answer.table.rows.size() == kMostRows) {
                            answer.cut = true;
                            break;
                        }
                        QStringList row;
                        for (int i = 0; i < record.count(); ++i) {
                            row << shown(query.value(i));
                        }
                        answer.table.rows << row;
                    }
                    more = !answer.cut && query.nextResult();
                }
            }
            if (run != nullptr) {
                run->session = 0;
            }
            if (answer.problem.isEmpty() && query.lastError().isValid()) {
                answer.problem = problemOf(query.lastError());
            }
        }
    }
    QSqlDatabase::removeDatabase(name);
    return answer;
}

// The program itself, or the one in the container.
QStringList mongoCommand(const core::DataConnection& connection) {
    if (connection.container.isEmpty()) {
        return {u"mongosh"_s};
    }
    return {u"docker"_s,          u"exec"_s,   u"-e"_s, u"DAYLAYER_MONGO"_s,
            connection.container, u"mongosh"_s};
}

QStringList kafkaCommand(const core::DataConnection& connection, const QString& tool,
                         const QStringList& arguments) {
    const QString server = u"%1:%2"_s.arg(connection.host).arg(connection.port);
    QStringList command;
    if (!connection.container.isEmpty()) {
        command = {u"docker"_s, u"exec"_s, connection.container};
    }
    // The tools have an .sh or not, and are in the path or not, depending on who packed them. The
    // script is always this one; what the user gave comes as arguments.
    command << u"sh"_s << u"-c"_s
            << u"PATH=\"$PATH:/opt/kafka/bin:/opt/bitnami/kafka/bin\"; t=\"$1\"; shift; "
               "command -v \"$t.sh\" >/dev/null && exec \"$t.sh\" \"$@\"; exec \"$t\" \"$@\""_s
            << u"sh"_s << tool << u"--bootstrap-server"_s << server;
    return command + arguments;
}

} // namespace

DataClient::DataClient(QObject* parent) : QObject(parent) {
    m_network.setTransferTimeout(kPatience);
}

void DataClient::stop() {
    if (const auto cancel = std::exchange(m_cancel, {})) {
        cancel();
    }
    delete m_job;
}

void DataClient::ask(const core::DataConnection& connection, const QString& password,
                     const QString& query, const Done& done) {
    stop();
    m_job = new QObject(this);
    // Not from within ask(), and after the job is over: `done` may ask again.
    const Done finish = [this, done, job = m_job](const DataAnswer& answer) {
        m_cancel = {};
        QTimer::singleShot(0, job, [this, done, answer] {
            stop();
            DataAnswer cut = answer;
            if (cut.table.rows.size() > kMostRows) {
                cut.table.rows.resize(kMostRows);
                cut.cut = true;
            }
            done(cut);
        });
    };
    static const QRegularExpression container(uR"(^(\w[\w.-]*)?$)"_s);
    if (!container.match(connection.container).hasMatch()) {
        finish({.problem = tr("That is not the name of a container.")});
    } else if (query.trimmed().isEmpty()) {
        finish({.problem = tr("There is nothing to ask.")});
    } else if (connection.kind == u"clickhouse") {
        askClickHouse(connection, password, query, finish);
    } else if (core::isSql(connection.kind)) {
        askSql(connection, password, query, finish);
    } else if (connection.kind == u"redis") {
        askRedis(connection, password, query, finish);
    } else if (connection.kind == u"mongodb") {
        askMongo(connection, password, query, finish);
    } else {
        askKafka(connection, query, finish);
    }
}

void DataClient::askSql(const core::DataConnection& connection, const QString& password,
                        const QString& query, const Done& done) {
    // Never deleted, so that quitting does not wait for a slow server.
    static auto* const threads = [] {
        auto* pool = new QThreadPool;
        pool->setMaxThreadCount(4);
        return pool;
    }();
    auto promise = std::make_shared<QPromise<DataAnswer>>();
    promise->start();
    promise->future().then(m_job, done);
    auto run = std::make_shared<SqlRun>();
    threads->start([promise, connection, password, query, run] {
        promise->addResult(sqlAnswer(connection, password, query, run.get()));
        promise->finish();
    });
    m_cancel = [connection, password, run] {
        run->stopped = true; // One that has no session yet looks at this first.
        if (const qint64 session = run->session; session != 0) {
            threads->start([connection, password, session] {
                (void)sqlAnswer(connection, password,
                                (connection.kind == u"mysql" ? u"KILL QUERY %1"_s
                                                             : u"SELECT pg_cancel_backend(%1)"_s)
                                    .arg(session));
            });
        }
    };
}

void DataClient::askClickHouse(const core::DataConnection& connection, const QString& password,
                               const QString& query, const Done& done) {
    QUrl url;
    url.setScheme(connection.encrypted ? u"https"_s : u"http"_s);
    url.setHost(connection.host);
    url.setPort(connection.port);
    url.setPath(u"/"_s);
    QUrlQuery settings{{u"default_format"_s, u"JSONCompact"_s},
                       {u"max_result_rows"_s, QString::number(kMostRows + 1)},
                       {u"result_overflow_mode"_s, u"break"_s},
                       {u"max_execution_time"_s, u"60"_s},
                       // Stop hangs up, and the server then ends a query that only reads.
                       {u"cancel_http_readonly_queries_on_client_close"_s, u"1"_s}};
    if (!connection.database.isEmpty()) {
        settings.addQueryItem(u"database"_s,
                              QString::fromLatin1(QUrl::toPercentEncoding(connection.database)));
    }
    if (connection.readOnly) {
        settings.addQueryItem(u"readonly"_s, u"2"_s); // 1 would refuse the settings above too.
    }
    url.setQuery(settings);
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"text/plain; charset=utf-8"_s);
    if (!connection.user.isEmpty()) {
        request.setRawHeader("X-ClickHouse-User", connection.user.toUtf8());
        request.setRawHeader("X-ClickHouse-Key", password.toUtf8());
    }
    QNetworkReply* reply = m_network.post(request, query.toUtf8());
    reply->setParent(m_job);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply, done](qint64 bytes) {
        if (bytes > kMostBytes) {
            done({.problem = tr("The answer is too big. Ask for less, with LIMIT.")});
            reply->disconnect();
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, m_job, [reply, done] {
        const QByteArray body = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            const QString said = QString::fromUtf8(body).trimmed();
            done({.problem = said.isEmpty() ? reply->errorString() : said});
            return;
        }
        DataAnswer answer{.table = core::clickHouseTable(body)};
        if (answer.table.columns.isEmpty()) {
            answer.note = body.trimmed().isEmpty() ? tr("Done") : QString::fromUtf8(body).trimmed();
        }
        done(answer);
    });
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one step after the other.
void DataClient::askRedis(const core::DataConnection& connection, const QString& password,
                          const QString& query, const Done& done) {
    QList<QStringList> commands;
    if (!password.isEmpty()) {
        commands << (connection.user.isEmpty() ? QStringList{u"AUTH"_s, password}
                                               : QStringList{u"AUTH"_s, connection.user, password});
    }
    if (!connection.database.isEmpty() && connection.database != u"0") {
        commands << QStringList{u"SELECT"_s, connection.database};
    }
    const qsizetype before = commands.size();
    for (const QString& line : query.split(u'\n')) {
        if (line.trimmed().isEmpty()) {
            continue;
        }
        const QStringList words = core::redisWords(line);
        if (words.isEmpty()) {
            done({.problem = tr("A quotation mark is not closed.")});
            return;
        }
        if (core::isEndless(words.constFirst())) {
            done({.problem = tr("%1 never ends, so it does not work here.")
                                 .arg(words.constFirst().toUpper())});
            return;
        }
        commands << words;
    }
    if (commands.size() == before) {
        done({.problem = tr("There is nothing to ask.")});
        return;
    }
    auto* socket = new QSslSocket(m_job);
    auto* limit = new QTimer(m_job);
    auto* look = new QTimer(m_job); // Not at each piece: a big answer comes in thousands.
    auto data = std::make_shared<QByteArray>();
    limit->setSingleShot(true);
    look->setSingleShot(true);
    const auto end = [socket, limit, look, done](const DataAnswer& answer) {
        limit->stop();
        look->stop();
        socket->disconnect();
        socket->abort();
        done(answer);
    };
    connect(limit, &QTimer::timeout, m_job,
            [end] { end({.problem = tr("The server took too long to answer.")}); });
    connect(socket, &QAbstractSocket::errorOccurred, m_job,
            [socket, end] { end({.problem = socket->errorString()}); });
    connect(socket, &QIODevice::readyRead, m_job, [socket, look, data, end] {
        data->append(socket->readAll());
        if (data->size() > kMostBytes) {
            end({.problem = tr("The answer is too big. Ask for less.")});
        } else if (!look->isActive()) {
            look->start(data->size() < 1'000'000 ? 0ms : 100ms);
        }
    });
    connect(look, &QTimer::timeout, m_job, [data, commands, before, end] {
        qsizetype at = 0;
        core::RedisReply reply;
        for (qsizetype i = 0; i < commands.size(); ++i) {
            const core::RedisRead result = core::readRedis(*data, at, reply);
            if (result == core::RedisRead::More) {
                return;
            }
            if (result == core::RedisRead::Broken) {
                end({.problem = tr("That is not how Redis answers.")});
                return;
            }
            const bool last = i + 1 == commands.size();
            if (reply.kind == core::RedisReply::Kind::Error && (last || i < before)) {
                end({.problem = reply.text});
                return;
            }
        }
        end({.table = core::redisTable(commands.constLast(), reply)});
    });
    const auto send = [socket, commands] {
        for (const QStringList& words : commands) {
            QList<QByteArray> bytes;
            for (const QString& word : words) {
                bytes << word.toUtf8();
            }
            socket->write(core::redisRequest(bytes));
        }
    };
    limit->start(20s);
    const auto port = static_cast<quint16>(connection.port);
    if (connection.encrypted) {
        connect(socket, &QSslSocket::encrypted, m_job, send);
        socket->connectToHostEncrypted(connection.host, port);
    } else {
        connect(socket, &QAbstractSocket::connected, m_job, send);
        socket->connectToHost(connection.host, port);
    }
}

void DataClient::askMongo(const core::DataConnection& connection, const QString& password,
                          const QString& query, const Done& done) {
    if (connection.container.isEmpty() && QStandardPaths::findExecutable(u"mongosh"_s).isEmpty()) {
        done({.problem = tr("Needs MongoDB's program mongosh. Or name the Docker container the "
                            "database runs in: it has its own.")});
        return;
    }
    runProgram(
        {.command = mongoCommand(connection) + QStringList{u"--nodb"_s, u"--quiet"_s, u"--norc"_s,
                                                           u"--eval"_s, core::mongoScript(query)},
         .input = {},
         .limit = kPatience,
         .environment = {{u"DAYLAYER_MONGO"_s, core::mongoUrl(connection, password)}}},
        m_job, [done](const ProgramResult& result) {
            const QByteArray mark = "DAYLAYER";
            const qsizetype at = result.output.lastIndexOf(mark);
            if (!result.ok || at < 0) {
                done({.problem = lastLine(result)});
                return;
            }
            // In a list, as a document must be an object or a list.
            const QJsonDocument document = QJsonDocument::fromJson(
                '[' + result.output.sliced(at + mark.size()).trimmed() + ']');
            const QJsonValue value = document.array().at(0);
            if (value.isNull()) {
                done({.note = tr("Done")});
            } else {
                const core::Table table = core::jsonTable(value);
                done({.table = table, .cut = table.rows.size() >= kMostRows});
            }
        });
}

void DataClient::askKafka(const core::DataConnection& connection, const QString& query,
                          const Done& done) {
    const QStringList words = query.simplified().split(u' ');
    const QString topic = words.value(1);
    static const QRegularExpression name(u"^[A-Za-z0-9._-]+$"_s); // What Kafka allows.
    const bool named = name.match(topic).hasMatch() && !topic.startsWith(u'-');
    const auto run = [&](const QString& tool, const QStringList& arguments,
                         const std::function<core::Table(const QString&)>& read) {
        runProgram(
            {.command = kafkaCommand(connection, tool, arguments), .input = {}, .limit = kPatience},
            m_job, [done, read](const ProgramResult& result) {
                if (!result.ok) {
                    done({.problem = lastLine(result)});
                } else {
                    done({.table = read(QString::fromUtf8(result.output))});
                }
            });
    };
    if (words.constFirst() == u"topics") {
        run(u"kafka-topics"_s, {u"--list"_s}, [](const QString& text) {
            core::Table table{.columns = {u"topic"_s}, .rows = {}};
            for (const QString& line : text.split(u'\n', Qt::SkipEmptyParts)) {
                table.rows << QStringList{line.trimmed()};
            }
            return table;
        });
    } else if (words.constFirst() == u"groups") {
        run(u"kafka-consumer-groups"_s, {u"--describe"_s, u"--all-groups"_s},
            [](const QString& text) { return core::kafkaGroups(text); });
    } else if (words.constFirst() == u"describe" && named) {
        run(u"kafka-topics"_s, {u"--describe"_s, u"--topic"_s, topic},
            [](const QString& text) { return core::kafkaPartitions(text); });
    } else if (words.constFirst() == u"read" && named) {
        readTopic(connection, topic, std::clamp(words.value(2, u"100"_s).toInt(), 1, 1000), done);
    } else {
        done({.problem = tr("Kafka knows here: topics, groups, describe TOPIC, read TOPIC and "
                            "read TOPIC 500.")});
    }
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one step after the other.
void DataClient::readTopic(const core::DataConnection& connection, const QString& topic, int count,
                           const Done& done) {
    const auto read = [this, connection, topic, count, done](const ProgramResult& result) {
        QList<core::KafkaEnd> ends;
        if (result.ok) {
            // The tool takes the topic as a pattern, so others may be there.
            ends = core::kafkaEnds(QString::fromUtf8(result.output), topic);
        }
        ends.removeIf([](const core::KafkaEnd& end) { return end.offset == 0; });
        if (!result.ok || ends.isEmpty()) {
            done(result.ok ? DataAnswer{.note = tr("No messages")}
                           : DataAnswer{.problem = lastLine(result)});
            return;
        }
        struct Gathered {
            core::Table table;
            qsizetype waiting = 0;
            QString problem;
        };
        auto gathered = std::make_shared<Gathered>();
        const bool some = ends.size() > kMostPartitions;
        ends.resize(std::min<qsizetype>(ends.size(), kMostPartitions));
        gathered->waiting = ends.size();
        const qint64 each = std::max<qint64>(1, count / ends.size());
        for (const core::KafkaEnd& end : std::as_const(ends)) {
            const qint64 from = std::max<qint64>(0, end.offset - each);
            runProgram(
                {.command = kafkaCommand(connection, u"kafka-console-consumer"_s,
                                         QStringList{u"--topic"_s, topic, u"--partition"_s,
                                                     QString::number(end.partition), u"--offset"_s,
                                                     QString::number(from), u"--max-messages"_s,
                                                     QString::number(end.offset - from),
                                                     u"--timeout-ms"_s, u"8000"_s} +
                                             core::kafkaProperties()),
                 .input = {},
                 .limit = kPatience},
                m_job, [gathered, some, done](const ProgramResult& part) {
                    const core::Table table = core::kafkaMessages(QString::fromUtf8(part.output));
                    gathered->table.columns = table.columns;
                    gathered->table.rows += table.rows;
                    if (!part.ok && table.rows.isEmpty()) {
                        gathered->problem = lastLine(part);
                    }
                    if (--gathered->waiting > 0) {
                        return;
                    }
                    std::ranges::stable_sort(gathered->table.rows, std::ranges::greater(),
                                             [](const QStringList& row) { return row.first(); });
                    done({.table = gathered->table,
                          .problem = gathered->table.rows.isEmpty() ? gathered->problem : QString(),
                          .note = some ? tr("From the first %1 partitions").arg(kMostPartitions)
                                       : QString()});
                });
        }
    };
    runProgram({.command = kafkaCommand(connection, u"kafka-get-offsets"_s, {u"--topic"_s, topic}),
                .input = {},
                .limit = kPatience},
               m_job, read);
}

} // namespace daylayer::app
