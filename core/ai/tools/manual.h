// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>

namespace daylayer::core {

struct ManualPage {
    QString path;
    QString text; // Markdown, as in site/.
};

// The parts of the user guide that fit `question` best, the best first, each with its page and
// heading (AI-127). Empty when no word fits.
[[nodiscard]] QString searchManual(const QList<ManualPage>& pages, const QString& question);

} // namespace daylayer::core
