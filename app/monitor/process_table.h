// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/system/proc.h"

#include <QAbstractListModel>
#include <QHash>
#include <QStringList>
#include <QVariantList>
#include <QtQmlIntegration>

namespace daylayer::app {

// The running programs, for the monitor's list (SYS-097, SYS-098). Reads only in refresh().
class ProcessTable : public QAbstractListModel {
    Q_OBJECT
    QML_NAMED_ELEMENT(ProcessTable)
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(QString search MEMBER m_search WRITE setSearch NOTIFY viewChanged)
    // "processor", "memory", "name" or "id".
    Q_PROPERTY(QString sortBy READ sortBy NOTIFY viewChanged)
    Q_PROPERTY(bool upwards READ upwards NOTIFY viewChanged)
    // "list", "tree" or "apps".
    Q_PROPERTY(QString shape MEMBER m_shape WRITE setShape NOTIFY viewChanged)
    // Those of the system and of other users too.
    Q_PROPERTY(bool everyone MEMBER m_everyone WRITE setEveryone NOTIFY viewChanged)

public:
    using QAbstractListModel::QAbstractListModel;

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    // One role, "entry": {key, name, icon, pid, count, processor, memory, own, depth}.
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QString sortBy() const { return m_sortBy; }
    [[nodiscard]] bool upwards() const { return m_upwards; }
    void setSearch(const QString& search);
    void setShape(const QString& shape);
    void setEveryone(bool everyone);

    // Reads /proc and shows it.
    void refresh();
    // Forgets what is only needed while it is shown.
    void clear();

    // Sorts by it, or turns the order round when it already does.
    Q_INVOKABLE void sortWith(const QString& what);
    // The apps that use the most of the processor now: [{name, processor}].
    Q_INVOKABLE [[nodiscard]] QVariantList busiest(int count) const;
    // More about a row: [{name, value}], for the user only.
    Q_INVOKABLE [[nodiscard]] QVariantList details(const QString& key) const;
    // What to say before ending it: what is lost.
    Q_INVOKABLE [[nodiscard]] QString warning(const QString& key, bool force) const;
    // These give a message, empty when it went well.
    Q_INVOKABLE [[nodiscard]] QString end(const QString& key, bool force);
    Q_INVOKABLE [[nodiscard]] QString openFolder(const QString& key) const;

signals:
    void viewChanged();

private:
    struct Row {
        QString key; // The pid and when it started, or the app.
        QString name;
        QString icon;
        core::ProcessStat process;
        double processor = 0; // Of the whole computer.
        qint64 memory = 0;
        bool own = false;
        int depth = 0;
        QStringList members{}; // The keys of an app's processes.
    };
    // What does not change while a process runs.
    struct Known {
        QString name;
        QString app;
        bool own = false;
        qint64 ticks = 0;
    };

    [[nodiscard]] static Known learn(const core::ProcessStat& process);
    void show();
    void sort(QList<Row>& rows) const;
    [[nodiscard]] static QList<Row> asTree(const QList<Row>& rows);
    [[nodiscard]] QList<Row> byApp(const QList<Row>& rows) const;
    [[nodiscard]] QString appName(const QString& app) const;
    [[nodiscard]] const Row* find(const QString& key) const;
    [[nodiscard]] QStringList keysOf(const QString& key) const;

    QList<Row> m_all;
    QList<Row> m_rows; // Those that are shown.
    QHash<QString, Known> m_known;
    struct App {
        QString name;
        QString icon;
    };
    QHash<QString, App> m_apps; // By .desktop file, in small letters.
    qint64 m_ticks = 0;         // Of all cores, the last time.
    QString m_search;
    QString m_sortBy = QStringLiteral("processor");
    QString m_shape = QStringLiteral("list");
    bool m_upwards = false;
    bool m_everyone = false;
};

} // namespace daylayer::app
