// SPDX-License-Identifier: GPL-3.0-or-later
#include "currency.h"

#include "core/answers/calculator.h"
#include "preferences.h"
#include "sources.h"

#include <QJsonDocument>
#include <QJsonObject>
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
// Public, no account or key; rates per US dollar, coins included.
const QString kCryptoUrl = u"https://api.coinbase.com/v2/exchange-rates?currency=USD"_s;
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

// A coin's code: "btc", "bitcoin"; empty for anything else.
QString cryptoOf(const QString& name) {
    static const QHash<QString, QString> names{
        {u"bitcoin"_s, u"BTC"_s},  {u"bitcoins"_s, u"BTC"_s}, {u"ether"_s, u"ETH"_s},
        {u"ethereum"_s, u"ETH"_s}, {u"solana"_s, u"SOL"_s},   {u"dogecoin"_s, u"DOGE"_s},
        {u"litecoin"_s, u"LTC"_s}, {u"cardano"_s, u"ADA"_s},  {u"ripple"_s, u"XRP"_s}};
    static const QStringList codes{u"BTC"_s, u"ETH"_s, u"SOL"_s,  u"DOGE"_s, u"LTC"_s,
                                   u"ADA"_s, u"XRP"_s, u"USDT"_s, u"USDC"_s, u"DOT"_s};
    const QString code = name.toUpper();
    return codes.contains(code) ? code : names.value(name.toLower());
}

// A coin, or any currency the bank knows.
QString anyCode(const QString& name) {
    const QString coin = cryptoOf(name);
    return coin.isEmpty() ? codeOf(name) : coin;
}

// "1,500" and "k" as 1500000.
double amountOf(const QString& digits, const QString& scale) {
    static const QHash<QString, double> scales{{u"k"_s, 1e3}, {u"m"_s, 1e6}, {u"b"_s, 1e9}};
    return QString(digits).remove(u',').toDouble() * scales.value(scale.toLower(), 1);
}

// The rates in Coinbase's JSON.
QHash<QString, double> coinRates(const QByteArray& body) {
    const QJsonObject all = QJsonDocument::fromJson(body)
                                .object()
                                .value(u"data"_s)
                                .toObject()
                                .value(u"rates"_s)
                                .toObject();
    QHash<QString, double> rates;
    for (auto it = all.begin(); it != all.end(); ++it) {
        if (const double value = it.value().toString().toDouble(); value > 0) {
            rates.insert(it.key(), value);
        }
    }
    return rates;
}

// The rates in the bank's XML.
QHash<QString, double> bankRates(const QByteArray& body) {
    static const QRegularExpression rate(u"currency='([A-Z]{3})'\\s+rate='([\\d.]+)'"_s);
    const QString xml = QString::fromUtf8(body);
    QHash<QString, double> rates;
    for (auto it = rate.globalMatch(xml); it.hasNext();) {
        const auto found = it.next();
        if (const double value = found.captured(2).toDouble(); value > 0) {
            rates.insert(found.captured(1), value);
        }
    }
    return rates;
}

PaletteItem downloadRow(bool crypto, const QString& problem, const PaletteAction& download) {
    QString title = crypto ? sources::tr("Get today's prices from Coinbase")
                           : sources::tr("Get today's rates from the European Central Bank");
    if (!problem.isEmpty()) {
        title = problem;
    }
    PaletteItem ask = item({}, title, u"icon:link"_s, {download});
    ask.subtitle = crypto ? sources::tr("Asks api.coinbase.com, without an account")
                          : sources::tr("Asks ecb.europa.eu");
    return ask;
}

} // namespace

QList<PaletteItem> Currency::answers(const QString& query) {
    static const QRegularExpression pattern(
        u"^(?<before>[$€£₹¥₩]|[a-z]{3,4}(?=\\s*\\d))?\\s*(?<amount>\\d[\\d,]*(?:\\.\\d+)?)(?<scale>[kmb](?![a-z]))?\\s*(?<after>[a-z]+|[$€£₹¥₩])?(?:\\s+(?:in|to|as)\\s+(?<to>[a-z]+|[$€£₹¥₩]))?$"_s,
        QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.match(query.simplified());
    const QString fromName = match.captured(match.hasCaptured(u"before") ? u"before" : u"after");
    QString toName = match.captured(u"to");
    if (toName.isEmpty()) {
        // "20 usd" alone goes into the user's own currency (CMD-139). Only for a code or a sign:
        // "100 pounds" may be a weight.
        const QString code = anyCode(fromName);
        const bool named = fromName.size() > 1 && fromName.compare(code, Qt::CaseInsensitive) != 0;
        if (named || code.isEmpty() || code == preferences::ownCurrency()) {
            return {};
        }
        toName = preferences::ownCurrency();
    }
    const bool crypto = !cryptoOf(fromName).isEmpty() || !cryptoOf(toName).isEmpty();
    const QString from = crypto ? anyCode(fromName) : codeOf(fromName);
    const QString to = crypto ? anyCode(toName) : codeOf(toName);
    if (!match.hasMatch() || from.isEmpty() || to.isEmpty()) {
        return {};
    }
    const Rates& source = crypto ? m_crypto : m_bank;
    const bool old = !source.fetched.isValid() ||
                     source.fetched.secsTo(QDateTime::currentDateTime()) > kMaxAgeSeconds;
    const PaletteAction refresh{.title = sources::tr("Get new rates"),
                                .icon = u"link"_s,
                                .run =
                                    [this, crypto] {
                                        download(crypto);
                                        return QString();
                                    },
                                .after = PaletteAction::After::Stay};
    if (source.rates.isEmpty() || old) {
        return {downloadRow(crypto, source.problem, refresh)};
    }
    if (!source.rates.contains(from) || !source.rates.contains(to)) {
        return {};
    }
    const double amount = amountOf(match.captured(u"amount"), match.captured(u"scale"));
    const double value = amount / source.rates.value(from) * source.rates.value(to);
    // Two decimals for money; more for a small share of a coin.
    constexpr double kCents = 100;
    constexpr int kDigits = 6;
    const double rounded = std::abs(value) >= 1 || !crypto
                               ? std::round(value * kCents) / kCents
                               : QString::number(value, 'g', kDigits).toDouble();
    PaletteItem result =
        item({}, core::formatGrouped(rounded) + u' ' + to, u"icon:calculator"_s,
             {sources::copyAction(sources::tr("Copy the answer"), core::formatNumber(rounded)),
              {.title = sources::tr("Swap currencies"),
               .icon = u"redo"_s,
               .run =
                   [this, amount, from, to] {
                       emit queryWanted(u"%1 %2 in %3"_s.arg(core::formatNumber(amount), to, from));
                       return QString();
                   },
               .after = PaletteAction::After::Stay},
              refresh});
    result.subtitle = (crypto ? sources::tr("%1 %2 at Coinbase's price")
                              : sources::tr("%1 %2 at the European Central Bank's rate"))
                          .arg(core::formatGrouped(amount), from);
    return {result};
}

void Currency::download(bool crypto) {
    if (m_network == nullptr) {
        m_network = std::make_unique<QNetworkAccessManager>();
    }
    QNetworkRequest request{QUrl(crypto ? kCryptoUrl : kRatesUrl)};
    request.setTransferTimeout(10s);
    QNetworkReply* reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, crypto] {
        reply->deleteLater();
        const QByteArray body = reply->read(kMaxReply);
        QHash<QString, double> rates = crypto ? coinRates(body) : bankRates(body);
        Rates& source = crypto ? m_crypto : m_bank;
        source.problem.clear();
        if (rates.isEmpty()) {
            source.problem = sources::tr("Could not get the rates. Press Enter to try again.");
        } else {
            rates.insert(crypto ? u"USD"_s : u"EUR"_s, 1);
            source.rates = rates;
            source.fetched = QDateTime::currentDateTime();
        }
        emit changed();
    });
}

} // namespace daylayer::app
