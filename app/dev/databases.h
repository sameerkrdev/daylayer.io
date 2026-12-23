// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/dev/connection.h"
#include "dev/data_client.h"
#include "dev/table_rows.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <functional>

namespace daylayer::app {

// The databases and queues the user has set up, what is in the chosen one, and the answer to the
// last question. Passwords are in the desktop's keyring. It asks nothing by itself.
class Databases : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Databases)
    QML_UNCREATABLE("Created in C++")
    // As core::connectionJson() has them.
    Q_PROPERTY(QVariantList connections READ connections NOTIFY connectionsChanged)
    Q_PROPERTY(QVariantMap chosen READ chosen NOTIFY chosenChanged)
    // What is in it: {group, name, kind, rows} as columns.
    Q_PROPERTY(daylayer::app::TableRows* parts READ parts CONSTANT)
    Q_PROPERTY(QString partsProblem READ partsProblem NOTIFY partsChanged)
    Q_PROPERTY(bool partsBusy READ partsBusy NOTIFY partsChanged)
    Q_PROPERTY(daylayer::app::TableRows* rows READ rows CONSTANT)
    Q_PROPERTY(QString query READ query NOTIFY queryChanged)
    Q_PROPERTY(QString problem READ problem NOTIFY answered)
    Q_PROPERTY(QString note READ note NOTIFY answered)
    Q_PROPERTY(bool busy READ busy NOTIFY answered)
    // The questions since Daylayer started, the newest first.
    Q_PROPERTY(QStringList asked READ asked NOTIFY queryChanged)

public:
    explicit Databases(QObject* parent = nullptr);

    [[nodiscard]] QVariantList connections() const;
    [[nodiscard]] QVariantMap chosen() const;
    [[nodiscard]] TableRows* parts() { return &m_parts; }
    [[nodiscard]] QString partsProblem() const { return m_partsProblem; }
    [[nodiscard]] bool partsBusy() const { return m_partsClient.isBusy(); }
    [[nodiscard]] TableRows* rows() { return &m_rows; }
    [[nodiscard]] QString query() const { return m_query; }
    [[nodiscard]] QString problem() const { return m_problem; }
    [[nodiscard]] QString note() const { return m_note; }
    [[nodiscard]] bool busy() const { return m_client.isBusy(); }
    [[nodiscard]] QStringList asked() const { return m_asked; }

    // {kind, host, port, user, database, encrypted, password} of an address, or {}.
    Q_INVOKABLE [[nodiscard]] static QVariantMap fromUrl(const QString& url);
    Q_INVOKABLE [[nodiscard]] static int usualPort(const QString& kind);
    // Saves it and opens it. An empty password keeps the one that is there, as long as the server
    // is the same.
    Q_INVOKABLE void save(const QVariantMap& connection, const QString& password);
    Q_INVOKABLE void remove(const QString& id);
    Q_INVOKABLE void choose(const QString& id);
    Q_INVOKABLE void chooseFile(); // Of SQLite; fileChosen() follows.
    Q_INVOKABLE void readParts();

    Q_INVOKABLE void run(const QString& query);
    Q_INVOKABLE void stop();
    // The first rows of a part, how it is made, and what the server does now.
    Q_INVOKABLE void openPart(int row);
    Q_INVOKABLE void describePart(int row);
    Q_INVOKABLE void showActivity();
    // All rows as CSV.
    Q_INVOKABLE void copyCsv() const;
    Q_INVOKABLE void saveCsv();

signals:
    void connectionsChanged();
    void chosenChanged();
    void partsChanged();
    void queryChanged();
    void answered();
    void fileChosen(const QString& path);

private:
    void write();
    // Reads the password first, then goes on with it.
    void withPassword(const std::function<void(const QString&)>& next);
    [[nodiscard]] QStringList partNames(int row) const;
    void end(const DataAnswer& answer);

    QList<core::DataConnection> m_connections;
    core::DataConnection m_chosen; // Its kind is empty while there is none.
    QString m_password;            // Of the chosen one, once it was read.
    bool m_hasPassword = false;
    int m_round = 0; // What was asked for the connection before does not count any more.
    TableRows m_parts;
    TableRows m_rows;
    DataClient m_partsClient;
    DataClient m_client;
    QString m_partsProblem;
    QString m_query;
    QString m_problem;
    QString m_note;
    QStringList m_asked;
    QElapsedTimer m_clock;
};

} // namespace daylayer::app
