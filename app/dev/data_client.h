// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/dev/connection.h"
#include "core/dev/table.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>

#include <functional>

namespace daylayer::app {

struct DataAnswer {
    core::Table table{};
    QString problem{}; // Empty when it went well.
    QString note{};    // Such as how many rows changed.
    bool cut = false;  // There are more rows.
};

// Asks one question after another to a database or queue. Each question has its own connection, so
// nothing stays open between them, and BEGIN means nothing to the next one.
class DataClient : public QObject {
    Q_OBJECT

public:
    using Done = std::function<void(const DataAnswer&)>;

    explicit DataClient(QObject* parent = nullptr);

    // Stops the question before. `done` follows once, unless it is stopped.
    // Redis takes several commands, one on each line, and the last answer counts.
    // Kafka takes "topics", "groups", "describe TOPIC" and "read TOPIC [how many]".
    void ask(const core::DataConnection& connection, const QString& password, const QString& query,
             const Done& done);
    // PostgreSQL and MySQL are told to end the query.
    // shortcut: SQLite goes on in its thread; ending it needs its library.
    void stop();
    [[nodiscard]] bool isBusy() const { return !m_job.isNull(); }

private:
    void askSql(const core::DataConnection& connection, const QString& password,
                const QString& query, const Done& done);
    void askClickHouse(const core::DataConnection& connection, const QString& password,
                       const QString& query, const Done& done);
    void askRedis(const core::DataConnection& connection, const QString& password,
                  const QString& query, const Done& done);
    void askMongo(const core::DataConnection& connection, const QString& password,
                  const QString& query, const Done& done);
    void askKafka(const core::DataConnection& connection, const QString& query, const Done& done);
    void readTopic(const core::DataConnection& connection, const QString& topic, int count,
                   const Done& done);

    QNetworkAccessManager m_network;
    QPointer<QObject> m_job;        // Owns all that the question needs.
    std::function<void()> m_cancel; // Ends it at the server; empty once it has answered.
};

} // namespace daylayer::app
