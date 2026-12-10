// SPDX-License-Identifier: GPL-3.0-or-later
#include "palette_model.h"

#include <QCoreApplication>

namespace daylayer::app {

PaletteModel::PaletteModel(const core::CommandRegistry& registry, QObject* parent)
    : QAbstractListModel(parent), m_registry(registry), m_results(registry.search({})) {}

int PaletteModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_results.size());
}

QVariant PaletteModel::data(const QModelIndex& index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const core::CommandDescriptor& command = m_results.at(static_cast<std::size_t>(index.row()));
    switch (role) {
    case Qt::DisplayRole:
    case kTitleRole:
        return command.title;
    case kModuleRole:
        return command.module;
    default:
        return {};
    }
}

QHash<int, QByteArray> PaletteModel::roleNames() const {
    return {{kTitleRole, "title"}, {kModuleRole, "module"}};
}

void PaletteModel::setQuery(const QString& query) {
    beginResetModel();
    m_results = m_registry.search(query);
    if (m_moduleVisible) {
        std::erase_if(m_results, [this](const core::CommandDescriptor& command) {
            return !m_moduleVisible(command.module);
        });
    }
    endResetModel();
}

void PaletteModel::setModuleFilter(const std::function<bool(const QString&)>& visible) {
    m_moduleVisible = visible;
}

QString PaletteModel::run(int row) {
    if (row < 0 || row >= rowCount()) {
        return tr("Nothing selected.");
    }
    const core::CommandDescriptor& command = m_results.at(static_cast<std::size_t>(row));
    if (command.id == u"app.quit") {
        QCoreApplication::quit();
        return {};
    }
    if (const auto action = m_actions.constFind(command.id); action != m_actions.cend()) {
        (*action)();
        return {};
    }
    return tr("Not available yet: this M0 prototype only lists commands.");
}

void PaletteModel::addAction(const QString& id, const std::function<void()>& action) {
    m_actions.insert(id, action);
}

} // namespace daylayer::app
