// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/commands/command_registry.h"

#include <QAbstractListModel>
#include <QtQmlIntegration>

#include <functional>
#include <vector>

namespace daylayer::app {

// Search results of the command registry, as shown in the palette.
class PaletteModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in C++")

public:
    static constexpr int kTitleRole = Qt::UserRole + 1;
    static constexpr int kModuleRole = Qt::UserRole + 2;

    explicit PaletteModel(const core::CommandRegistry& registry, QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void setQuery(const QString& query);
    // Runs the command in the given row. Returns a message for the user, empty on success.
    Q_INVOKABLE QString run(int row);

    // Makes the command `id` runnable from the palette.
    void addAction(const QString& id, const std::function<void()>& action);

    // Commands whose module this returns false for are left out of the results.
    void setModuleFilter(const std::function<bool(const QString& module)>& visible);

private:
    const core::CommandRegistry& m_registry;
    std::vector<core::CommandDescriptor> m_results;
    QHash<QString, std::function<void()>> m_actions;
    std::function<bool(const QString&)> m_moduleVisible;
};

} // namespace daylayer::app
