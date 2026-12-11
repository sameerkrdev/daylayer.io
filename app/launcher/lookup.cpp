// SPDX-License-Identifier: GPL-3.0-or-later
#include "lookup.h"

#include "sources.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrlQuery>

#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using sources::item;

constexpr qint64 kMaxReply = 500'000;
constexpr qsizetype kMaxMeanings = 8;

// Weather codes of the World Meteorological Organization, as open-meteo.com gives them.
QString skyOf(int code) {
    // NOLINTBEGIN(readability-magic-numbers): the codes themselves.
    if (code == 0) {
        return sources::tr("clear");
    }
    if (code <= 3) {
        return sources::tr("cloudy");
    }
    if (code <= 48) {
        return sources::tr("fog");
    }
    if (code <= 57) {
        return sources::tr("drizzle");
    }
    if (code <= 67 || (code >= 80 && code <= 82)) {
        return sources::tr("rain");
    }
    if (code <= 77 || code == 85 || code == 86) {
        return sources::tr("snow");
    }
    return sources::tr("thunderstorm");
    // NOLINTEND(readability-magic-numbers)
}

QString degrees(const QJsonValue& value) {
    return QString::number(qRound(value.toDouble())) + u"°C"_s;
}

} // namespace

QList<PaletteItem> Lookup::answers(const QString& query) {
    static const QRegularExpression pattern(
        u"^(weather|define)\\s+(?:in\\s+|for\\s+)?([\\p{L}][\\p{L} ,'-]{1,60})$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.match(query.simplified());
    if (!match.hasMatch()) {
        return {};
    }
    const bool weather = match.captured(1).compare(u"weather", Qt::CaseInsensitive) == 0;
    const QString text = match.captured(2);
    const QString key = (weather ? u"weather:"_s : u"define:"_s) + text.toLower();
    QList<PaletteItem> result;
    const QList<Line> lines = m_found.value(key);
    for (const auto& [title, more] : lines) {
        PaletteItem row = item({}, title, weather ? u"icon:theme"_s : u"icon:text"_s,
                               {sources::copyAction(sources::tr("Copy"), title)});
        row.subtitle = more;
        row.text = title + u'\n' + more;
        result.append(row);
    }
    if (!result.isEmpty()) {
        return result;
    }
    PaletteItem ask = item({},
                           weather ? sources::tr("Get the weather in %1").arg(text)
                                   : sources::tr("Look up “%1”").arg(text),
                           u"icon:link"_s,
                           {{.title = sources::tr("Look up"),
                             .icon = u"link"_s,
                             .run =
                                 [this, weather, key, text] {
                                     if (weather) {
                                         findWeather(key, text);
                                     } else {
                                         findMeaning(key, text);
                                     }
                                     return QString();
                                 },
                             .after = PaletteAction::After::Stay}});
    ask.subtitle =
        weather ? sources::tr("Asks open-meteo.com") : sources::tr("Asks dictionaryapi.dev");
    return {ask};
}

void Lookup::get(const QUrl& url, const std::function<void(const QByteArray&)>& done) {
    if (m_network == nullptr) {
        m_network = std::make_unique<QNetworkAccessManager>();
    }
    QNetworkRequest request(url);
    request.setTransferTimeout(10s);
    QNetworkReply* reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        done(reply->read(kMaxReply));
    });
}

void Lookup::finish(const QString& key, const QList<Line>& lines) {
    m_found.insert(key,
                   lines.isEmpty() ? QList<Line>{{sources::tr("Nothing was found."), {}}} : lines);
    emit changed();
}

void Lookup::findWeather(const QString& key, const QString& place) {
    QUrl search(u"https://geocoding-api.open-meteo.com/v1/search"_s);
    search.setQuery(QUrlQuery{{u"name"_s, place}, {u"count"_s, u"1"_s}});
    get(search, [this, key](const QByteArray& found) {
        const QJsonObject where = QJsonDocument::fromJson(found)
                                      .object()
                                      .value(u"results"_s)
                                      .toArray()
                                      .first()
                                      .toObject();
        if (where.isEmpty()) {
            finish(key, {});
            return;
        }
        QUrl forecast(u"https://api.open-meteo.com/v1/forecast"_s);
        forecast.setQuery(QUrlQuery{
            {u"latitude"_s, QString::number(where.value(u"latitude"_s).toDouble())},
            {u"longitude"_s, QString::number(where.value(u"longitude"_s).toDouble())},
            {u"current"_s, u"temperature_2m,apparent_temperature,weather_code,wind_speed_10m"_s},
            {u"daily"_s, u"weather_code,temperature_2m_max,temperature_2m_min"_s},
            {u"timezone"_s, u"auto"_s},
            {u"forecast_days"_s, u"5"_s}});
        const QString name =
            where.value(u"name"_s).toString() + u", "_s + where.value(u"country"_s).toString();
        get(forecast, [this, key, name](const QByteArray& reply) {
            const QJsonObject all = QJsonDocument::fromJson(reply).object();
            const QJsonObject now = all.value(u"current"_s).toObject();
            QList<Line> lines;
            if (!now.isEmpty()) {
                lines.append({u"%1, %2"_s.arg(degrees(now.value(u"temperature_2m"_s)),
                                              skyOf(now.value(u"weather_code"_s).toInt())),
                              sources::tr("%1. Feels like %2, wind %3 km/h")
                                  .arg(name, degrees(now.value(u"apparent_temperature"_s)))
                                  .arg(qRound(now.value(u"wind_speed_10m"_s).toDouble()))});
            }
            const QJsonObject days = all.value(u"daily"_s).toObject();
            const QJsonArray dates = days.value(u"time"_s).toArray();
            const auto of = [&days](const QString& field, int day) {
                return days.value(field).toArray().at(day);
            };
            for (int day = 0; day < dates.size(); ++day) {
                const QDate date = QDate::fromString(dates.at(day).toString(), Qt::ISODate);
                lines.append({sources::tr("%1 to %2, %3")
                                  .arg(degrees(of(u"temperature_2m_min"_s, day)),
                                       degrees(of(u"temperature_2m_max"_s, day)),
                                       skyOf(of(u"weather_code"_s, day).toInt())),
                              QLocale().toString(date, u"dddd"_s)});
            }
            finish(key, lines);
        });
    });
}

void Lookup::findMeaning(const QString& key, const QString& word) {
    const QUrl url(u"https://api.dictionaryapi.dev/api/v2/entries/en/"_s +
                   QString::fromLatin1(QUrl::toPercentEncoding(word)));
    get(url, [this, key](const QByteArray& reply) {
        QList<Line> lines;
        const QJsonArray entries = QJsonDocument::fromJson(reply).array();
        for (const QJsonValue entry : entries) {
            const QJsonArray meanings = entry.toObject().value(u"meanings"_s).toArray();
            for (const QJsonValue meaning : meanings) {
                const QString part = meaning.toObject().value(u"partOfSpeech"_s).toString();
                const QJsonArray all = meaning.toObject().value(u"definitions"_s).toArray();
                for (const QJsonValue definition : all) {
                    lines.append({definition.toObject().value(u"definition"_s).toString(), part});
                }
            }
        }
        finish(key, lines.first(std::min(lines.size(), kMaxMeanings)));
    });
}

} // namespace daylayer::app
