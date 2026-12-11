// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "palette_item.h"

#include <QDateTime>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>

#include <memory>

namespace daylayer::app {

// "20 usd in eur", at the European Central Bank's daily rates. Nothing is downloaded until the
// user asks for it in the palette; then the rates stay in memory.
class Currency : public QObject {
    Q_OBJECT

public:
    [[nodiscard]] QList<PaletteItem> answers(const QString& query);

signals:
    void changed(); // Rates have arrived, or not.

private:
    void download();

    std::unique_ptr<QNetworkAccessManager> m_network;
    QHash<QString, double> m_rates; // Per euro.
    QDateTime m_fetched;
    QString m_problem;
};

} // namespace daylayer::app
