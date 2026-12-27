// SPDX-License-Identifier: GPL-3.0-or-later
#include "dev/table_rows.h"

#include <QCollator>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr int kWords = Qt::UserRole;
constexpr int kMissing = kWords + 1;
constexpr qsizetype kLineLetters = 300;

} // namespace

int TableRows::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : count();
}

int TableRows::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_table.columns.size());
}

QVariant TableRows::data(const QModelIndex& index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const QString& text = m_table.rows.at(m_order.at(index.row())).at(index.column());
    if (role == kMissing) {
        return text.isNull();
    }
    return role == kWords ? text.first(std::min(text.size(), kLineLetters)).replace(u'\n', u'↵')
                          : QVariant();
}

QHash<int, QByteArray> TableRows::roleNames() const {
    return {{kWords, "words"}, {kMissing, "missing"}};
}

void TableRows::show(core::Table table) {
    for (QStringList& row : table.rows) {
        row.resize(table.columns.size()); // What data() relies on.
    }
    if (table.columns == m_table.columns) {
        // The order still speaks of the old rows until arrange() has made the new one.
        m_table.rows.swap(table.rows);
        arrange();
        return;
    }
    beginResetModel();
    m_table = std::move(table);
    m_order.clear();
    m_search.clear();
    m_sorted = -1;
    m_upwards = true;
    endResetModel();
    emit columnsChanged();
    arrange();
}

void TableRows::arrange() {
    QList<qsizetype> order;
    for (qsizetype i = 0; i < m_table.rows.size(); ++i) {
        if (m_search.isEmpty() ||
            std::ranges::any_of(m_table.rows.at(i), [this](const QString& text) {
                return text.contains(m_search, Qt::CaseInsensitive);
            })) {
            order << i;
        }
    }
    if (m_sorted >= 0) {
        QCollator collator;
        collator.setNumericMode(true);
        collator.setCaseSensitivity(Qt::CaseInsensitive);
        std::ranges::stable_sort(order, [&](qsizetype one, qsizetype other) {
            const QString& a = m_table.rows.at(m_upwards ? one : other).at(m_sorted);
            const QString& b = m_table.rows.at(m_upwards ? other : one).at(m_sorted);
            bool numbers = false;
            bool both = false;
            const double first = a.toDouble(&numbers);
            const double second = b.toDouble(&both);
            return numbers && both ? first < second : collator.compare(a, b) < 0;
        });
    }
    const auto before = static_cast<int>(m_order.size());
    const auto after = static_cast<int>(order.size());
    if (after > before) {
        beginInsertRows({}, before, after - 1);
        m_order = std::move(order);
        endInsertRows();
    } else if (after < before) {
        beginRemoveRows({}, after, before - 1);
        m_order = std::move(order);
        endRemoveRows();
    } else {
        m_order = std::move(order);
    }
    if (const int same = std::min(before, after); same > 0 && !m_table.columns.isEmpty()) {
        emit dataChanged(index(0, 0), index(same - 1, columnCount() - 1));
    }
    emit viewChanged();
}

void TableRows::setSearch(const QString& search) {
    if (search != m_search) {
        m_search = search;
        arrange();
    }
}

void TableRows::sortWith(int column) {
    if (column != m_sorted) {
        m_sorted = column;
        m_upwards = true;
    } else if (m_upwards) {
        m_upwards = false;
    } else {
        m_sorted = -1;
    }
    arrange();
}

QString TableRows::at(int row, int column) const {
    return m_table.rows.value(m_order.value(row, -1)).value(column);
}

QVariantMap TableRows::entry(int row) const {
    QVariantMap result;
    for (int i = 0; i < columnCount(); ++i) {
        result.insert(m_table.columns.at(i), at(row, i));
    }
    return result;
}

int TableRows::find(const QVariantMap& entry) const {
    QList<int> named;
    QList<int> every;
    for (int i = 0; i < columnCount(); ++i) {
        every << i;
        // Containers and pods: their state and age change while they stay the same.
        if (m_names.contains(m_table.columns.at(i))) {
            named << i;
        }
    }
    const QList<int>& compared = named.isEmpty() ? every : named;
    for (int row = 0; row < count(); ++row) {
        if (std::ranges::all_of(compared, [&](int column) {
                return at(row, column) == entry.value(m_table.columns.at(column)).toString();
            })) {
            return row;
        }
    }
    return -1;
}

QVariantList TableRows::fields(int row) const {
    QVariantList result;
    for (int i = 0; i < columnCount(); ++i) {
        result << QVariantMap{{u"name"_s, m_table.columns.at(i)}, {u"value"_s, at(row, i)}};
    }
    return result;
}

int TableRows::letters(int column) const {
    qsizetype most = m_table.columns.value(column).size() + 2;
    for (const QStringList& row : m_table.rows) {
        most = std::max(most, row.value(column).size());
    }
    return static_cast<int>(std::min(most, kLineLetters));
}

} // namespace daylayer::app
