// SPDX-License-Identifier: GPL-3.0-or-later
#include "lookup.h"

#include "core/answers/answers.h"
#include "launch.h"
#include "preferences.h"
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

#include <algorithm>
#include <chrono>
#include <utility>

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

// open-meteo.com answers in Celsius.
QString degrees(const QJsonValue& value) {
    const double celsius = value.toDouble();
    return preferences::fahrenheit() ? QString::number(qRound((celsius * 9 / 5) + 32)) + u"°F"_s
                                     : QString::number(qRound(celsius)) + u"°C"_s;
}

// The unit is in it, as the lines found are kept as text.
QString weatherKey(const QString& place) {
    return (preferences::fahrenheit() ? u"weather-f:"_s : u"weather:"_s) + place.toLower();
}

// Every third hour of the next twelve, and the greatest chance of rain in them; empty when the
// service said nothing (CMD-123).
std::pair<QString, QString> nextHours(const QJsonObject& hourly) {
    constexpr qsizetype kStep = 3;
    const QJsonArray times = hourly.value(u"time"_s).toArray();
    const QJsonArray warmth = hourly.value(u"temperature_2m"_s).toArray();
    const QJsonArray rain = hourly.value(u"precipitation_probability"_s).toArray();
    QStringList parts;
    int most = 0;
    for (qsizetype hour = 0; hour < std::min(times.size(), warmth.size()); ++hour) {
        most = std::max(most, qRound(rain.at(hour).toDouble()));
        if (hour > 0 && hour % kStep == 0) {
            parts.append(u"%1 %2"_s.arg(times.at(hour).toString().section(u'T', 1),
                                        degrees(warmth.at(hour))));
        }
    }
    return parts.isEmpty()
               ? std::pair<QString, QString>()
               : std::pair(parts.join(u",  "_s),
                           sources::tr("The next hours, chance of rain up to %1%").arg(most));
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
    const QString key = weather ? weatherKey(text) : u"define:"_s + text.toLower();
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

QStringList Lookup::weatherNow(const QString& place) {
    const QString key = weatherKey(place);
    const QList<Line> lines = m_found.value(key);
    const bool known = lines.size() > 1; // One line says that nothing was found.
    const auto wait = known ? 30min : 2min;
    QElapsedTimer& asked = m_asked[key];
    if (!asked.isValid() || asked.durationElapsed() > wait) {
        asked.start();
        findWeather(key, place);
    }
    if (lines.isEmpty()) {
        return {};
    }
    // "1°C to 7°C, rain" is today's; the card has room for the span only.
    return known ? QStringList{lines.constFirst().first, lines.at(1).first.section(u',', 0, 0)}
                 : QStringList{lines.constFirst().first};
}

QList<PaletteItem> Lookup::translation(const QString& query) {
    auto asked =
        core::translationAsked(query, preferences::translateFrom(), preferences::translateTo());
    if (!asked) {
        return {};
    }
    if (asked->from == u"auto") { // The words decide, or English where they do not say.
        const QString guess = core::guessLanguage(asked->text);
        if (!guess.isEmpty() && guess != asked->to) {
            asked->from = guess;
        } else {
            asked->from = asked->to != u"en" ? u"en"_s : preferences::translateTo();
        }
        if (asked->from == asked->to) {
            return {};
        }
    }
    const QString from = core::languageName(asked->from);
    const QString to = core::languageName(asked->to);
    const QString key = u"translate:%1|%2|"_s.arg(asked->from, asked->to) + asked->text;
    QUrl inBrowser(u"https://translate.google.com/"_s);
    inBrowser.setQuery(QUrlQuery{{u"sl"_s, asked->from},
                                 {u"tl"_s, asked->to},
                                 {u"text"_s, asked->text},
                                 {u"op"_s, u"translate"_s}});
    const PaletteAction browser{.title = sources::tr("Open in Google Translate"),
                                .icon = u"link"_s,
                                .run = [inBrowser] { return launch::open(inBrowser); }};
    const PaletteAction swap{.title = sources::tr("Swap languages"),
                             .icon = u"redo"_s,
                             .run =
                                 [this, text = asked->text, from, to] {
                                     emit queryWanted(u"translate %1 from %2 to %3"_s.arg(
                                         text, to.toLower(), from.toLower()));
                                     return QString();
                                 },
                             .after = PaletteAction::After::Stay};
    const QList<Line> lines = m_found.value(key);
    if (!lines.isEmpty()) {
        const QString translated = lines.constFirst().first;
        const qsizetype words = translated.split(u' ', Qt::SkipEmptyParts).size();
        PaletteItem row = item(
            {}, translated, u"icon:text"_s,
            {sources::copyAction(sources::tr("Copy the translation"), translated),
             sources::copyAction(sources::tr("Copy the original"), asked->text), swap, browser});
        row.subtitle = lines.constFirst().second.isEmpty()
                           ? sources::tr("%1 from %2, %3 characters, %4 words by MyMemory")
                                 .arg(to, from)
                                 .arg(translated.size())
                                 .arg(words)
                           : lines.constFirst().second;
        row.text = translated;
        row.asked = asked->text;
        return {row};
    }
    PaletteItem ask =
        item({}, sources::tr("Translate “%1” into %2").arg(asked->text, to), u"icon:link"_s,
             {{.title = sources::tr("Translate"),
               .icon = u"link"_s,
               .run =
                   [this, key, asked] {
                       translate(key, asked->text, asked->from, asked->to);
                       return QString();
                   },
               .after = PaletteAction::After::Stay},
              swap,
              browser});
    ask.subtitle = sources::tr("From %1. Asks MyMemory (mymemory.translated.net)").arg(from);
    if (preferences::translateOffline()) { // The window has Argos Translate, and what it misses.
        ask.actions.first() = {
            .title = sources::tr("Translate"), .icon = u"text"_s, .run = [this, asked] {
                emit windowWanted(asked->text, asked->from, asked->to);
                return QString();
            }};
        ask.subtitle = sources::tr("From %1, on this computer").arg(from);
    }
    return {ask};
}

void Lookup::translate(const QString& key, const QString& text, const QString& from,
                       const QString& to) {
    get(core::translationUrl(text, from, to), [this, key](const QByteArray& reply) {
        const core::Translated translated = core::translationIn(reply);
        if (translated.text.isEmpty()) {
            m_found.insert(key, {{sources::tr("MyMemory gave no translation. Press Enter on "
                                              "Open in Google Translate instead."),
                                  translated.problem}});
            emit changed();
            return;
        }
        finish(key, {{translated.text, {}}});
    });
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
            {u"hourly"_s, u"temperature_2m,precipitation_probability"_s},
            {u"forecast_hours"_s, u"13"_s},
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
            if (const Line hours = nextHours(all.value(u"hourly"_s).toObject());
                !hours.first.isEmpty()) {
                lines.append(hours);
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
