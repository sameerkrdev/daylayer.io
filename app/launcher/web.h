// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"
#include "palette_item.h"

#include <QList>
#include <QString>
#include <QUrl>

#include <cstdint>

// Web pages and searches, in the browser and with the search engine chosen in Settings. Nothing
// here goes online itself: it hands an address to the browser.
namespace daylayer::app::web {

struct Browser {
    QString id; // Its .desktop file.
    QString name;
};
[[nodiscard]] QList<Browser> browsers();

// Both return a message for the user, empty on success.
[[nodiscard]] QString open(const QUrl& url);
[[nodiscard]] QString search(const QString& text);

// `link` with {query}, or its named fields, filled in (see core::fillLink).
[[nodiscard]] QUrl filledIn(const QString& link, const QString& query);
// `text` as a web address, or an empty URL.
[[nodiscard]] QUrl address(const QString& text);

// "Search the web for...", nothing for an empty query.
[[nodiscard]] QList<PaletteItem> searchItems(const QString& query);

// Sites to search directly: "!yt lofi" searches YouTube.
struct Site {
    QString key;
    QString name;
    QString link; // With {query}, or "site:" and a host to look only there with the web search.
};
// Where a site wants the words: after "?name=", as the last part of the path, or nowhere, for
// sites without a search of their own.
enum class QueryKind : std::uint8_t { Parameter, Path, Within };
// The link for a Site, from an address that the user typed. One with {query} in it is taken as it
// is. Empty when it is not an address, or the parameter is not a plain word.
[[nodiscard]] QString siteLink(const QString& typed, QueryKind kind, const QString& parameter);
[[nodiscard]] QString searchSite(const Site& site, const QString& query);
[[nodiscard]] const QList<Site>& sites();
// The user's own, and how to add one. addSite() returns a problem for the user, or nothing.
[[nodiscard]] QList<Site> ownSites(const core::PaletteStore& store);
[[nodiscard]] QString addSite(core::PaletteStore& store, const QString& key, const QString& address,
                              QueryKind kind, const QString& parameter);

} // namespace daylayer::app::web
