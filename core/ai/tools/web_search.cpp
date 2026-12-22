// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/tools/web_search.h"

#include "core/ai/provider.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr int kResults = 8;
constexpr qsizetype kMaxText = 1000;

} // namespace

std::optional<SearchRequest> searchRequest(const SearchService& service, const QString& query) {
    const QByteArray encoded = QUrl::toPercentEncoding(query);
    if (service.kind == u"brave") {
        QUrl url(u"https://api.search.brave.com/res/v1/web/search"_s);
        url.setQuery(QString::fromLatin1("count=" + QByteArray::number(kResults) + "&q=" + encoded),
                     QUrl::StrictMode);
        return SearchRequest{
            .url = url, .body = {}, .keyHeader = "X-Subscription-Token", .keyPrefix = {}};
    }
    if (service.kind == u"tavily") {
        const QJsonObject body{{u"query"_s, query}, {u"max_results"_s, kResults}};
        return SearchRequest{.url = QUrl(u"https://api.tavily.com/search"_s),
                             .body = QJsonDocument(body).toJson(QJsonDocument::Compact),
                             .keyHeader = "Authorization",
                             .keyPrefix = "Bearer "};
    }
    if (service.kind == u"searxng" && isAllowedAddress(service.address)) {
        QString address = service.address;
        while (address.endsWith(u'/')) {
            address.chop(1);
        }
        QUrl url(address + u"/search"_s);
        url.setQuery(QString::fromLatin1("format=json&q=" + encoded), QUrl::StrictMode);
        return SearchRequest{
            .url = url, .body = {}, .keyHeader = "Authorization", .keyPrefix = "Bearer "};
    }
    return std::nullopt;
}

QString searchResults(const QByteArray& reply) {
    const QJsonObject root = QJsonDocument::fromJson(reply).object();
    // Brave has them in web.results, the others in results.
    const QJsonArray list = root.contains(u"web"_s)
                                ? root.value(u"web"_s).toObject().value(u"results"_s).toArray()
                                : root.value(u"results"_s).toArray();
    QStringList result;
    for (qsizetype i = 0; i < std::min<qsizetype>(kResults, list.size()); ++i) {
        const QJsonObject entry = list.at(i).toObject();
        const QString text =
            entry.value(entry.contains(u"content"_s) ? u"content"_s : u"description"_s).toString();
        result.append(entry.value(u"title"_s).toString() + u'\n' +
                      entry.value(u"url"_s).toString() + u'\n' + text.left(kMaxText));
    }
    return result.join(u"\n\n"_s);
}

} // namespace daylayer::core
