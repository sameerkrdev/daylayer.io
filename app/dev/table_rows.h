// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/dev/table.h"

#include <QAbstractTableModel>
#include <QHash>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

namespace daylayer::app {

// A table of texts for a TableView, with a search and a sort order of its own.
class TableRows : public QAbstractTableModel {
    Q_OBJECT
    QML_NAMED_ELEMENT(TableRows)
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(QStringList columns READ columns NOTIFY columnsChanged)
    Q_PROPERTY(int count READ count NOTIFY viewChanged)
    Q_PROPERTY(int all READ all NOTIFY viewChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY viewChanged)
    Q_PROPERTY(int sorted READ sorted NOTIFY viewChanged)
    Q_PROPERTY(bool upwards READ upwards NOTIFY viewChanged)

public:
    using QAbstractTableModel::QAbstractTableModel;

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] int columnCount(const QModelIndex& parent = {}) const override;
    // The roles "words", cut to what fits on a line, and "missing" for a value that is not there.
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    // With the same columns as before, the search, the order and the place stay.
    void show(core::Table table);
    [[nodiscard]] const core::Table& table() const { return m_table; }

    [[nodiscard]] QStringList columns() const { return m_table.columns; }
    [[nodiscard]] int count() const { return static_cast<int>(m_order.size()); }
    [[nodiscard]] int all() const { return static_cast<int>(m_table.rows.size()); }
    [[nodiscard]] QString search() const { return m_search; }
    void setSearch(const QString& search);
    [[nodiscard]] int sorted() const { return m_sorted; }
    [[nodiscard]] bool upwards() const { return m_upwards; }

    // Sorts by it, then the other way round, then as it came.
    Q_INVOKABLE void sortWith(int column);
    // The whole value, and a row as {column: value} or [{name, value}].
    Q_INVOKABLE [[nodiscard]] QString at(int row, int column) const;
    Q_INVOKABLE [[nodiscard]] QVariantMap entry(int row) const;
    Q_INVOKABLE [[nodiscard]] QVariantList fields(int row) const;
    // Where the row with these values is now, by its columns that name it if it has such; or -1.
    Q_INVOKABLE [[nodiscard]] int find(const QVariantMap& entry) const;
    // How many letters its widest text has.
    Q_INVOKABLE [[nodiscard]] int letters(int column) const;

    // The columns that name a row whose other values change, for find().
    void setNames(const QStringList& columns) { m_names = columns; }

signals:
    void columnsChanged();
    void viewChanged();

private:
    // Lays the rows out anew, keeping the rows of the view where they are.
    void arrange();

    core::Table m_table;
    QList<qsizetype> m_order; // The rows that are shown.
    QString m_search;
    QStringList m_names;
    int m_sorted = -1;
    bool m_upwards = true;
};

} // namespace daylayer::app
