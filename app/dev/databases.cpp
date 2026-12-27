// SPDX-License-Identifier: GPL-3.0-or-later
#include "dev/databases.h"

#include "ai/secrets.h"
#include "core/ai/private_file.h"
#include "launcher/launch.h"
#include "platform/linux/portal.h"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMostAsked = 50;

QString filePath() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/databases.json"_s;
}

// The server is in it, so that a changed address does not get the password of another one.
QString secretName(const core::DataConnection& connection) {
    return u"data:%1:%2@%3:%4"_s.arg(connection.id, connection.user, connection.host)
        .arg(connection.port);
}

// A name in a mongosh or Redis line.
QString inQuotes(QString text) {
    return u'"' + text.replace(u'\\', u"\\\\"_s).replace(u'"', u"\\\""_s) + u'"';
}

} // namespace

Databases::Databases(QObject* parent) : QObject(parent) {
    const QJsonArray kept = core::readKeptFile(filePath()).array();
    for (const QJsonValue entry : kept) {
        const core::DataConnection connection = core::dataConnection(entry.toObject());
        if (!connection.kind.isEmpty() && !connection.id.isEmpty()) {
            m_connections << connection;
        }
    }
}

void Databases::write() {
    QJsonArray list;
    for (const core::DataConnection& connection : std::as_const(m_connections)) {
        list << core::connectionJson(connection);
    }
    core::makePrivateFolder(QFileInfo(filePath()).path());
    if (!core::writePrivateFile(filePath(), QJsonDocument(list).toJson())) {
        m_problem = tr("The connection could not be saved.");
        emit answered();
    }
    emit connectionsChanged();
}

QVariantList Databases::connections() const {
    QVariantList list;
    for (const core::DataConnection& connection : m_connections) {
        list << core::connectionJson(connection).toVariantMap();
    }
    return list;
}

QVariantMap Databases::chosen() const {
    return m_chosen.kind.isEmpty() ? QVariantMap() : core::connectionJson(m_chosen).toVariantMap();
}

QVariantMap Databases::fromUrl(const QString& url) {
    QString password;
    const core::DataConnection connection = core::connectionFromUrl(url, password);
    if (connection.kind.isEmpty()) {
        return {};
    }
    QVariantMap result = core::connectionJson(connection).toVariantMap();
    result.insert(u"password"_s, password);
    return result;
}

int Databases::usualPort(const QString& kind) {
    return core::usualPort(kind);
}

void Databases::save(const QVariantMap& connection, const QString& password) {
    core::DataConnection made = core::dataConnection(QJsonObject::fromVariantMap(connection));
    if (made.kind.isEmpty()) {
        return;
    }
    if (made.name.isEmpty()) {
        if (made.kind == u"sqlite") {
            made.name = QFileInfo(made.file).fileName();
        } else {
            made.name =
                made.database.isEmpty() ? made.host : u"%1 on %2"_s.arg(made.database, made.host);
        }
    }
    auto place = std::ranges::find(m_connections, made.id, &core::DataConnection::id);
    if (made.id.isEmpty() || place == m_connections.end()) {
        made.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_connections << made;
    } else {
        if (secretName(*place) != secretName(made)) {
            secrets::remove(secretName(*place), this, [](const QString&) {});
        }
        *place = made;
    }
    write();
    if (password.isEmpty()) {
        choose(made.id);
        return;
    }
    secrets::store(secretName(made), password, this,
                   [this, id = made.id, password](const QString& problem) {
                       choose(id);
                       // Without a keyring it works until Daylayer stops.
                       if (!problem.isEmpty() && m_chosen.id == id) {
                           m_password = password;
                           m_hasPassword = true;
                           readParts();
                           m_problem = tr("The desktop's keyring did not take the password. It is "
                                          "kept until Daylayer stops.");
                           emit answered();
                       }
                   });
}

void Databases::remove(const QString& id) {
    const auto place = std::ranges::find(m_connections, id, &core::DataConnection::id);
    if (place == m_connections.end()) {
        return;
    }
    secrets::remove(secretName(*place), this, [](const QString&) {});
    m_connections.erase(place);
    write();
    if (m_chosen.id == id) {
        choose({});
    }
}

void Databases::choose(const QString& id) {
    const auto place = std::ranges::find(m_connections, id, &core::DataConnection::id);
    ++m_round;
    m_client.stop();
    m_partsClient.stop();
    m_chosen = place == m_connections.end() ? core::DataConnection() : *place;
    m_password.clear();
    m_hasPassword = m_chosen.kind == u"sqlite" || m_chosen.kind == u"kafka";
    m_parts.show({});
    m_rows.show({});
    m_query.clear();
    m_partsProblem.clear();
    m_problem.clear();
    m_note.clear();
    emit chosenChanged();
    emit queryChanged();
    emit answered();
    emit partsChanged();
    readParts();
}

void Databases::chooseFile() {
    platform::chooseFile(this, tr("Choose a SQLite database"), false, [this](const QUrl& url) {
        if (url.isLocalFile()) {
            emit fileChosen(url.toLocalFile());
        }
    });
}

void Databases::withPassword(const std::function<void(const QString&)>& next) {
    if (m_hasPassword) {
        next(m_password);
        return;
    }
    secrets::read(secretName(m_chosen), this,
                  [this, next, round = m_round](const QString& password, const QString& /*why*/) {
                      if (round != m_round) {
                          return;
                      }
                      // Without one the server says itself whether it needs it.
                      if (!m_hasPassword) {
                          m_password = password;
                          m_hasPassword = !password.isEmpty();
                      }
                      next(m_password);
                  });
}

void Databases::readParts() {
    if (m_chosen.kind.isEmpty()) {
        return;
    }
    QString question = core::isSql(m_chosen.kind) ? core::tablesQuery(m_chosen.kind) : QString();
    if (m_chosen.kind == u"redis") {
        question = u"SCAN 0 COUNT 1000"_s;
    } else if (m_chosen.kind == u"mongodb") {
        question = u"db.getCollectionInfos({}, {nameOnly: true})"_s;
    } else if (m_chosen.kind == u"kafka") {
        question = u"topics"_s;
    }
    withPassword([this, question](const QString& password) {
        m_partsClient.ask(m_chosen, password, question, [this](const DataAnswer& answer) {
            core::Table parts{.columns = {u"group"_s, u"name"_s, u"kind"_s, u"rows"_s}, .rows = {}};
            const core::Table& table = answer.table;
            if (core::isSql(m_chosen.kind)) {
                parts.rows = table.rows;
            } else {
                // The first column that has names: Redis numbers its rows, Kafka has just one.
                const qsizetype name =
                    std::max(table.columns.indexOf(u"name"_s), table.columns.indexOf(u"value"_s));
                const qsizetype kind = table.columns.indexOf(u"type"_s);
                for (const QStringList& row : table.rows) {
                    parts.rows << QStringList{
                        {}, row.value(std::max<qsizetype>(0, name)), row.value(kind), {}};
                }
            }
            m_parts.show(parts);
            m_partsProblem = answer.problem;
            emit partsChanged();
        });
        emit partsChanged();
    });
}

void Databases::run(const QString& query) {
    if (m_chosen.kind.isEmpty() || query.trimmed().isEmpty()) {
        return;
    }
    if (query != m_query) {
        m_rows.show({}); // Its order and search were for the question before.
    }
    m_query = query;
    m_asked.removeAll(query);
    m_asked.prepend(query);
    m_asked.resize(std::min(m_asked.size(), kMostAsked));
    emit queryChanged();
    withPassword([this, query](const QString& password) {
        m_clock.start();
        m_client.ask(m_chosen, password, query, [this](const DataAnswer& answer) { end(answer); });
        m_problem.clear();
        m_note.clear();
        emit answered();
    });
}

void Databases::end(const DataAnswer& answer) {
    m_problem = answer.problem;
    m_note.clear();
    if (answer.problem.isEmpty()) {
        m_rows.show(answer.table);
        QStringList parts;
        if (!answer.table.columns.isEmpty()) {
            const int count = m_rows.all();
            if (answer.cut) {
                parts << tr("The first %1 rows").arg(count);
            } else {
                parts << (count == 1 ? tr("1 row") : tr("%1 rows").arg(count));
            }
        }
        if (!answer.note.isEmpty()) {
            parts << answer.note;
        }
        parts << tr("%1 ms").arg(m_clock.elapsed());
        m_note = parts.join(u" · "_s);
    }
    emit answered();
}

void Databases::stop() {
    m_client.stop();
    m_note = m_chosen.kind == u"postgres" || m_chosen.kind == u"mysql"
                 ? tr("Stopped. The database was told to end it.")
                 : tr("No longer waiting. The database may still finish it.");
    emit answered();
}

QStringList Databases::partNames(int row) const {
    return {m_parts.at(row, 0), m_parts.at(row, 1)};
}

void Databases::openPart(int row) {
    const QStringList names = partNames(row);
    const QString& name = names.at(1);
    if (name.isEmpty()) {
        return;
    }
    if (core::isSql(m_chosen.kind)) {
        run(core::rowsQuery(m_chosen.kind, names));
    } else if (m_chosen.kind == u"mongodb") {
        run(u"db.getCollection(%1).find().limit(200)"_s.arg(inQuotes(name)));
    } else if (m_chosen.kind == u"kafka") {
        run(u"read "_s + name);
    } else {
        // What reads it depends on what it is.
        const QString key = inQuotes(name);
        withPassword([this, key](const QString& password) {
            m_client.ask(m_chosen, password, u"TYPE "_s + key, [this, key](const DataAnswer& type) {
                const QString kind = type.table.rows.value(0).value(0);
                static const QHash<QString, QString> readers{
                    {u"hash"_s, u"HGETALL %1"_s},
                    {u"list"_s, u"LRANGE %1 0 199"_s},
                    {u"set"_s, u"SRANDMEMBER %1 200"_s},
                    {u"zset"_s, u"ZRANGE %1 0 199 WITHSCORES"_s},
                    {u"stream"_s, u"XREVRANGE %1 + - COUNT 100"_s}};
                if (type.problem.isEmpty()) {
                    run(readers.value(kind, u"GET %1"_s).arg(key));
                } else {
                    end(type);
                }
            });
        });
    }
}

void Databases::describePart(int row) {
    const QStringList names = partNames(row);
    if (names.at(1).isEmpty()) {
        return;
    }
    if (core::isSql(m_chosen.kind)) {
        run(core::structureQuery(m_chosen.kind, names));
    } else if (m_chosen.kind == u"mongodb") {
        run(u"db.getCollection(%1).getIndexes()"_s.arg(inQuotes(names.at(1))));
    } else if (m_chosen.kind == u"kafka") {
        run(u"describe "_s + names.at(1));
    } else {
        run(u"TTL "_s + inQuotes(names.at(1)));
    }
}

void Databases::showActivity() {
    run(m_chosen.kind == u"kafka" ? u"groups"_s : core::activityQuery(m_chosen.kind));
}

void Databases::copyCsv() const {
    launch::copy(core::toCsv(m_rows.table()));
}

void Databases::saveCsv() {
    platform::chooseSaveFile(this, tr("Save the rows"), u"rows.csv"_s, {}, [this](const QUrl& url) {
        const bool saved =
            url.isLocalFile() &&
            core::writePrivateFile(url.toLocalFile(), core::toCsv(m_rows.table()).toUtf8());
        m_note = saved ? tr("Saved") : tr("The file could not be written.");
        emit answered();
    });
}

} // namespace daylayer::app
