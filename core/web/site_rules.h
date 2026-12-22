// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QStringList>
#include <QUrl>

#include <array>

// What Daylayer may fetch from websites by itself, once the user turned it on (ADR 0032).
namespace daylayer::core {

// Whether `url` is an https address of a public website: a host name with a dot, the usual port,
// no login in it, and no name that stands for the local network.
[[nodiscard]] bool mayFetch(const QUrl& url);
// Whether opening `url` may give something away or do something, such as a link to reset a
// password: words for that in it, or a long value that nobody would type. A guess, on the careful
// side.
[[nodiscard]] bool looksPrivate(const QUrl& url);
// Whether `other` belongs to the site `host`: the same without "www.", or a name under it.
[[nodiscard]] bool isSameSite(const QString& host, const QString& other);
// Whether an address is one on the public internet; IPv4 as "::ffff:a.b.c.d". Not this computer,
// not the local network, and none of the ranges that lead to them in another way.
[[nodiscard]] bool isPublicAddress(const std::array<quint8, 16>& address);

struct PageFacts {
    QString title;
    QUrl picture; // Empty when there is none that mayFetch() on the same site.
    QList<QUrl> icons;
};
// Reads the start of a page for what it says about itself. `url` is where it came from.
[[nodiscard]] PageFacts pageFacts(const QByteArray& html, const QUrl& url);

} // namespace daylayer::core
