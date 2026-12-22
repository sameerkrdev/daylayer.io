// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <optional>

namespace daylayer::core {

// The user's own search service (AI-136).
struct SearchService {
    QString kind;    // "brave", "tavily" or "searxng"; empty for none.
    QString address; // Of the user's SearXNG; the others have their own.

    bool operator==(const SearchService&) const = default;
};

// What to ask it. With a `body` it is a POST.
struct SearchRequest {
    QUrl url;
    QByteArray body;
    QByteArray keyHeader; // The header the key goes in, and what comes before the key.
    QByteArray keyPrefix;
};
[[nodiscard]] std::optional<SearchRequest> searchRequest(const SearchService& service,
                                                         const QString& query);
// Titles, addresses and short texts from its reply; empty when there are none.
[[nodiscard]] QString searchResults(const QByteArray& reply);

} // namespace daylayer::core
