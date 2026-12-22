// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"
#include "core/palette/reminder.h"
#include "palette_item.h"

#include <QObject>
#include <QTimer>

namespace daylayer::app {

// Timers and reminders: a notification when the time comes, or when Daylayer starts if that was
// later.
class Reminders : public QObject {
    Q_OBJECT

public:
    explicit Reminders(core::PaletteStore& store);

    // "Remind you at 17:30: call mum", if the query asks for one.
    [[nodiscard]] QList<PaletteItem> answers(const QString& query);
    // Those still to come; Enter removes one.
    [[nodiscard]] QList<PaletteItem> list();

    // Tells of those that are due, and waits for the next one.
    void check();

signals:
    void changed();

private:
    core::PaletteStore& m_store;
    QTimer m_timer;
};

} // namespace daylayer::app
