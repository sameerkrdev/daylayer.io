// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "palette_item.h"

#include <QElapsedTimer>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>

#include <functional>
#include <memory>
#include <utility>

namespace daylayer::app {

// "weather delhi" (open-meteo.com), "define serendipity" (dictionaryapi.dev) and "hello in german"
// (MyMemory, mymemory.translated.net). Nothing is asked of any until the user chooses that row in
// the palette; answers stay in memory.
class Lookup : public QObject {
    Q_OBJECT

public:
    [[nodiscard]] QList<PaletteItem> answers(const QString& query);
    // "hello in german" (CMD-114).
    [[nodiscard]] QList<PaletteItem> translation(const QString& query);
    // The weather there now and today's span ("3°C, cloudy", "1°C to 7°C"), for the palette's
    // card. Asks when it has none from the last half hour; empty until the answer comes.
    [[nodiscard]] QStringList weatherNow(const QString& place);

signals:
    // To translate on this computer, in the translation window.
    void windowWanted(const QString& text, const QString& from, const QString& to);
    void queryWanted(const QString& text); // To type into the palette, for "Swap languages".
    void changed();                        // An answer has arrived, or a problem.

private:
    using Line = std::pair<QString, QString>; // What, and more about it.
    void get(const QUrl& url, const std::function<void(const QByteArray&)>& done);
    void findWeather(const QString& key, const QString& place);
    void findMeaning(const QString& key, const QString& word);
    void translate(const QString& key, const QString& text, const QString& from, const QString& to);
    void finish(const QString& key, const QList<Line>& lines);

    std::unique_ptr<QNetworkAccessManager> m_network;
    QHash<QString, QElapsedTimer> m_asked; // When weatherNow() asked.
    QHash<QString, QList<Line>> m_found;   // By kind and text: "weather:delhi".
};

} // namespace daylayer::app
