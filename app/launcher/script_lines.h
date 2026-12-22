// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources.h"

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QTimer>

namespace daylayer::app {

// The first line that each inline script printed (CMD-147). A script with a refresh time runs
// again when the palette opens after that time, and while it is open; never while it is hidden.
class ScriptLines : public QObject {
    Q_OBJECT

public:
    ScriptLines();

    // What it printed last, or nothing. From now on it is run when it is due.
    [[nodiscard]] QString line(const sources::InlineScript& script);
    // Runs it now; changed() follows.
    void run(const sources::InlineScript& script);
    // While the palette is open.
    void setActive(bool active);

signals:
    void changed();

private:
    struct Known {
        sources::InlineScript script;
        QString line;
        QDateTime ran;
        bool running = false;
    };

    void runDue();

    QHash<QString, Known> m_known; // By path.
    QTimer m_timer;
};

} // namespace daylayer::app
