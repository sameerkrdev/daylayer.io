// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "palette_item.h"

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>

#include <functional>
#include <memory>
#include <utility>

namespace daylayer::app {

// "weather delhi" (open-meteo.com) and "define serendipity" (dictionaryapi.dev). Nothing is
// asked of either until the user chooses that row in the palette; answers stay in memory.
class Lookup : public QObject {
    Q_OBJECT

public:
    [[nodiscard]] QList<PaletteItem> answers(const QString& query);

signals:
    void changed(); // An answer has arrived, or a problem.

private:
    using Line = std::pair<QString, QString>; // What, and more about it.
    void get(const QUrl& url, const std::function<void(const QByteArray&)>& done);
    void findWeather(const QString& key, const QString& place);
    void findMeaning(const QString& key, const QString& word);
    void finish(const QString& key, const QList<Line>& lines);

    std::unique_ptr<QNetworkAccessManager> m_network;
    QHash<QString, QList<Line>> m_found; // By kind and text: "weather:delhi".
};

} // namespace daylayer::app
