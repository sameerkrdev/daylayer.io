// SPDX-License-Identifier: GPL-3.0-or-later
#include "currency.h"

#include "core/answers/calculator.h"
#include "sources.h"

#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>

#include <chrono>
#include <cmath>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using sources::item;

const QString kRatesUrl = u"https://www.ecb.europa.eu/stats/eurofxref/eurofxref-daily.xml"_s;
constexpr qint64 kMaxAgeSeconds = 43'200; // Twelve hours.
constexpr qint64 kMaxReply = 200'000;

// "usd", "$" or "dollars" as the bank's code; empty for a currency it has no rate for.
QString codeOf(const QString& name) {
    static const QHash<QString, QString> names{
        {u"$"_s, u"USD"_s}, {u"dollar"_s, u"USD"_s}, {u"dollars"_s, u"USD"_s},
        {u"€"_s, u"EUR"_s}, {u"euro"_s, u"EUR"_s},   {u"euros"_s, u"EUR"_s},
        {u"£"_s, u"GBP"_s}, {u"pound"_s, u"GBP"_s},  {u"pounds"_s, u"GBP"_s},
        {u"₹"_s, u"INR"_s}, {u"rupee"_s, u"INR"_s},  {u"rupees"_s, u"INR"_s},
        {u"¥"_s, u"JPY"_s}, {u"yen"_s, u"JPY"_s},    {u"yuan"_s, u"CNY"_s},
        {u"₩"_s, u"KRW"_s}, {u"won"_s, u"KRW"_s},    {u"francs"_s, u"CHF"_s},
        {u"rs"_s, u"INR"_s}};
    static const QStringList codes{u"EUR"_s, u"USD"_s, u"JPY"_s, u"CZK"_s, u"DKK"_s, u"GBP"_s,
                                   u"HUF"_s, u"PLN"_s, u"RON"_s, u"SEK"_s, u"CHF"_s, u"ISK"_s,
                                   u"NOK"_s, u"TRY"_s, u"AUD"_s, u"BRL"_s, u"CAD"_s, u"CNY"_s,
                                   u"HKD"_s, u"IDR"_s, u"ILS"_s, u"INR"_s, u"KRW"_s, u"MXN"_s,
                                   u"MYR"_s, u"NZD"_s, u"PHP"_s, u"SGD"_s, u"THB"_s, u"ZAR"_s};
    const QString code = name.toUpper();
    return codes.contains(code) ? code : names.value(name.toLower());
}

} // namespace

QList<PaletteItem> Currency::answers(const QString& query) {
    static const QRegularExpression pattern(
        u"^(?<before>[$€£₹¥₩])?\\s*(?<amount>\\d[\\d,]*(?:\\.\\d+)?)\\s*(?<after>[a-z]+|[$€£₹¥₩])?\\s+(?:in|to|as)\\s+(?<to>[a-z]+|[$€£₹¥₩])$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.match(query.simplified());
    const QString from =
        codeOf(match.captured(match.hasCaptured(u"before") ? u"before" : u"after"));
    const QString to = codeOf(match.captured(u"to"));
    if (!match.hasMatch() || from.isEmpty() || to.isEmpty()) {
        return {};
    }
    const bool old =
        !m_fetched.isValid() || m_fetched.secsTo(QDateTime::currentDateTime()) > kMaxAgeSeconds;
    if (m_rates.isEmpty() || old) {
        const QString title = m_problem.isEmpty()
                                  ? sources::tr("Get today's rates from the European Central Bank")
                                  : m_problem;
        return {item({}, title, u"icon:link"_s,
                     {{.title = sources::tr("Download"),
                       .icon = u"link"_s,
                       .run =
                           [this] {
                               download();
                               return QString();
                           },
                       .after = PaletteAction::After::Stay}})};
    }
    if (!m_rates.contains(from) || !m_rates.contains(to)) {
        return {};
    }
    const double amount = match.captured(u"amount").remove(u',').toDouble();
    const double value = amount / m_rates.value(from) * m_rates.value(to);
    const double rounded = std::round(value * 100) / 100;
    PaletteItem result =
        item({}, core::formatGrouped(rounded) + u' ' + to, u"icon:calculator"_s,
             {sources::copyAction(sources::tr("Copy the answer"), core::formatNumber(rounded))});
    result.subtitle = sources::tr("%1 %2 at the European Central Bank's rate")
                          .arg(core::formatGrouped(amount), from);
    return {result};
}

void Currency::download() {
    if (m_network == nullptr) {
        m_network = std::make_unique<QNetworkAccessManager>();
    }
    QNetworkRequest request{QUrl(kRatesUrl)};
    request.setTransferTimeout(10s);
    QNetworkReply* reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        static const QRegularExpression rate(u"currency='([A-Z]{3})'\\s+rate='([\\d.]+)'"_s);
        const QString xml = QString::fromUtf8(reply->read(kMaxReply));
        QHash<QString, double> rates;
        for (auto it = rate.globalMatch(xml); it.hasNext();) {
            const auto found = it.next();
            if (const double value = found.captured(2).toDouble(); value > 0) {
                rates.insert(found.captured(1), value);
            }
        }
        m_problem.clear();
        if (rates.isEmpty()) {
            m_problem = sources::tr("Could not get the rates. Press Enter to try again.");
        } else {
            rates.insert(u"EUR"_s, 1);
            m_rates = rates;
            m_fetched = QDateTime::currentDateTime();
        }
        emit changed();
    });
}

} // namespace daylayer::app
