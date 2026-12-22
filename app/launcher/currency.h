// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "palette_item.h"

#include <QDateTime>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>

#include <memory>

namespace daylayer::app {

// "20 usd in eur", or "20 usd" into the user's own currency, at the European Central Bank's daily
// rates, and "1 btc in usd" at Coinbase's public rates (api.coinbase.com, no account). Nothing is
// downloaded until the user asks for it in the palette; then the rates stay in memory.
class Currency : public QObject {
    Q_OBJECT

public:
    [[nodiscard]] QList<PaletteItem> answers(const QString& query);

signals:
    void queryWanted(const QString& text); // To type into the palette, for "Swap currencies".
    void changed();                        // Rates have arrived, or not.

private:
    // The bank's rates, or with `crypto` Coinbase's.
    void download(bool crypto);

    // Rates from one source, per one of its base currency.
    struct Rates {
        QHash<QString, double> rates;
        QDateTime fetched;
        QString problem;
    };

    std::unique_ptr<QNetworkAccessManager> m_network;
    Rates m_bank;   // Per euro.
    Rates m_crypto; // Per US dollar.
};

} // namespace daylayer::app
