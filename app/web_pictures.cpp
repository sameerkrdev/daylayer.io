// SPDX-License-Identifier: GPL-3.0-or-later
#include "web_pictures.h"

#include "core/web/site_rules.h"
#include "preferences.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkProxyFactory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr qsizetype kMostPage = qsizetype{512} * 1024;
constexpr qsizetype kMostIcon = qsizetype{512} * 1024;
constexpr qsizetype kMostPicture = qsizetype{3} * 1024 * 1024;
constexpr int kIconSize = 64;
constexpr int kPictureSize = 640;
constexpr int kMostSide = 4096;
constexpr int kDays = 30; // Until it is fetched anew.
constexpr qsizetype kMostFiles = 600;
constexpr int kAtOnce = 2;
constexpr int kRedirects = 4;
constexpr auto kTimeout = 10s;

QString folder() {
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u"/web-pictures"_s;
}

// The names say nothing about the sites.
QString fileFor(const QString& what, const QString& ending) {
    return folder() + u'/' +
           QString::fromLatin1(
               QCryptographicHash::hash(what.toUtf8(), QCryptographicHash::Sha256).toHex()) +
           ending;
}

bool isFresh(const QString& path) {
    const QFileInfo info(path);
    return info.exists() && info.lastModified().daysTo(QDateTime::currentDateTime()) < kDays;
}

bool write(const QString& path, const QByteArray& bytes) {
    if (!QDir().mkpath(folder())) {
        return false;
    }
    constexpr auto kOwner = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
    QFile::setPermissions(folder(), kOwner | QFileDevice::ExeOwner);
    QFileInfoList all = QDir(folder()).entryInfoList(QDir::Files, QDir::Time | QDir::Reversed);
    while (all.size() >= kMostFiles) {
        QFile::remove(all.takeFirst().filePath()); // The oldest.
    }
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.setPermissions(kOwner) &&
           file.write(bytes) == bytes.size() && file.commit();
}

// A picture from a website as a small PNG of our own; empty for anything else. The formats are
// those that Qt reads itself, chosen by the bytes, never SVG.
// shortcut: decoded in this process, on its main thread, with limits; a helper process of its own
// would keep a flaw in a decoder away from the user's data.
QByteArray smallPicture(QByteArray bytes, int side) {
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    static const QList<QByteArray> known{"png", "jpeg", "gif", "webp", "ico"};
    const QSize size = reader.size();
    if (!known.contains(reader.format()) || size.isEmpty() || size.width() > kMostSide ||
        size.height() > kMostSide) {
        return {};
    }
    const QImage image = reader.read();
    if (image.isNull()) {
        return {};
    }
    const QImage small =
        image.width() > side || image.height() > side
            ? image.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation)
            : image;
    QByteArray png;
    QBuffer out(&png);
    out.open(QIODevice::WriteOnly);
    return small.convertToFormat(QImage::Format_ARGB32).save(&out, "PNG") ? png : QByteArray();
}

std::optional<QString> publicAddress(const QHostInfo& host) {
    const QList<QHostAddress> all = host.addresses();
    // One private address among them is enough to stay away.
    const bool good = !all.isEmpty() && std::ranges::all_of(all, [](const QHostAddress& address) {
        const Q_IPV6ADDR six = address.toIPv6Address();
        std::array<quint8, 16> bytes{};
        std::ranges::copy(six.c, bytes.begin());
        return core::isPublicAddress(bytes);
    });
    if (!good) {
        return std::nullopt;
    }
    const auto four = std::ranges::find(all, QHostAddress::IPv4Protocol, &QHostAddress::protocol);
    const QHostAddress& chosen = four == all.end() ? all.constFirst() : *four;
    return chosen.toString();
}

QUrl linkOf(const QString& text) {
    return {text.trimmed(), QUrl::StrictMode};
}

} // namespace

QString WebPictures::icon(const QString& host) {
    const QString path = fileFor(u"icon:"_s + host.toLower(), u".png"_s);
    return preferences::webIcons() && isFresh(path) ? QUrl::fromLocalFile(path).toString()
                                                    : QString();
}

QVariantMap WebPictures::page(const QString& link) {
    const QString about = fileFor(u"page:"_s + link.trimmed(), u".json"_s);
    QFile file(about);
    if (!preferences::webPreviews() || !isFresh(about) || !file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QString picture = fileFor(u"page:"_s + link.trimmed(), u".png"_s);
    return {{u"title"_s, QJsonDocument::fromJson(file.readAll())[u"title"_s].toString()},
            {u"image"_s,
             QFileInfo::exists(picture) ? QUrl::fromLocalFile(picture).toString() : QString()}};
}

bool WebPictures::throughProxy() {
    const QList<QNetworkProxy> proxies = QNetworkProxyFactory::proxyForQuery(
        QNetworkProxyQuery(QUrl(u"https://daylayer.io"_s))); // Only asks which proxy it would be.
    return !proxies.isEmpty() && proxies.constFirst().type() != QNetworkProxy::NoProxy;
}

void WebPictures::wantIcon(const QString& host) {
    const QString known = host.toLower();
    QUrl home;
    home.setScheme(u"https"_s);
    home.setHost(known);
    if (!preferences::webIcons() || !core::mayFetch(home) || !icon(known).isEmpty() ||
        m_tried.contains(u"icon:"_s + known)) {
        return;
    }
    m_tried.insert(u"icon:"_s + known);
    home.setPath(u"/favicon.ico"_s);
    fetchIcon(known, {home});
}

void WebPictures::fetchIcon(const QString& host, QList<QUrl> places) {
    if (places.isEmpty()) {
        return;
    }
    const QUrl place = places.takeFirst();
    const bool guess = place.path() == u"/favicon.ico";
    fetch({.url = place,
           .site = host,
           .most = kMostIcon,
           .done = [this, host, places, guess](const QByteArray& body, const QUrl& /*from*/) {
               const QByteArray png = smallPicture(body, kIconSize);
               if (!png.isEmpty()) {
                   if (write(fileFor(u"icon:"_s + host, u".png"_s), png)) {
                       told();
                   }
                   return;
               }
               if (!guess || !places.isEmpty()) {
                   fetchIcon(host, places);
                   return;
               }
               // The site's first page says where its icon is.
               QUrl home;
               home.setScheme(u"https"_s);
               home.setHost(host);
               home.setPath(u"/"_s);
               fetch({.url = home,
                      .site = host,
                      .most = kMostPage,
                      .startIsEnough = true,
                      .done = [this, host](const QByteArray& html, const QUrl& from) {
                          constexpr qsizetype kMostIcons = 3;
                          QList<QUrl> icons = core::pageFacts(html, from).icons;
                          icons.removeIf([](const QUrl& icon) {
                              return icon.path() == u"/favicon.ico"; // Tried already.
                          });
                          fetchIcon(host, icons.first(std::min(icons.size(), kMostIcons)));
                      }});
           }});
}

void WebPictures::wantPage(const QString& link) {
    const QUrl url = linkOf(link);
    if (!preferences::webPreviews() || !core::mayFetch(url) || core::looksPrivate(url) ||
        m_tried.contains(u"page:"_s + link.trimmed()) || !page(link).isEmpty()) {
        return;
    }
    m_tried.insert(u"page:"_s + link.trimmed());
    fetch({.url = url.adjusted(QUrl::RemoveFragment),
           .site = url.host(),
           .most = kMostPage,
           .startIsEnough = true,
           .done = [this, link](const QByteArray& html, const QUrl& from) {
               const core::PageFacts facts = core::pageFacts(html, from);
               if (facts.picture.isEmpty()) {
                   keepPage(link, facts.title, {});
                   return;
               }
               fetch({.url = facts.picture,
                      .site = from.host(),
                      .most = kMostPicture,
                      .done = [this, link, title = facts.title](const QByteArray& picture,
                                                                const QUrl& /*from*/) {
                          keepPage(link, title, picture);
                      }});
           }});
}

void WebPictures::keepPage(const QString& link, const QString& title, const QByteArray& picture) {
    const QString name = u"page:"_s + link.trimmed();
    const QByteArray png = smallPicture(picture, kPictureSize);
    if (title.isEmpty() && png.isEmpty()) {
        return;
    }
    QFile::remove(fileFor(name, u".png"_s));
    if (!png.isEmpty()) {
        write(fileFor(name, u".png"_s), png);
    }
    if (write(fileFor(name, u".json"_s),
              QJsonDocument(QJsonObject{{u"title"_s, title}}).toJson(QJsonDocument::Compact))) {
        told();
    }
}

void WebPictures::told() {
    ++m_revision;
    emit changed();
}

void WebPictures::empty() {
    QDir(folder()).removeRecursively();
    m_waiting.clear();
    m_tried.clear();
    told();
}

void WebPictures::fetch(const Wanted& wanted) {
    m_waiting.append(wanted);
    next();
}

void WebPictures::next() {
    while (m_running < kAtOnce && !m_waiting.isEmpty()) {
        ++m_running;
        look(m_waiting.takeFirst());
    }
}

void WebPictures::finish(const Wanted& wanted, const QByteArray& body) {
    --m_running;
    wanted.done(body, wanted.url);
    next();
}

// Finds the address first and then connects to that very one, so that a name cannot lead to the
// local network, not even when it changes in between.
void WebPictures::look(const Wanted& wanted) {
    if (!core::mayFetch(wanted.url) || throughProxy()) {
        // Later, as next() may be running.
        QTimer::singleShot(0, this, [this, wanted] { finish(wanted); });
        return;
    }
    [[maybe_unused]] const auto found = [this, wanted](const QHostInfo& host) {
        if (const auto address = publicAddress(host)) {
            ask(wanted, *address);
        } else {
            finish(wanted);
        }
    };
#ifndef __clang_analyzer__ // It does not see that Qt frees the function it is given.
    QHostInfo::lookupHost(wanted.url.host(QUrl::FullyEncoded), this, found);
#endif
}

void WebPictures::ask(const Wanted& wanted, const QString& address) {
    // One of its own for each request: no cookies, cache or connections are shared.
    auto* network = new QNetworkAccessManager(this);
    network->setProxy(QNetworkProxy::NoProxy);
    const QString host = wanted.url.host(QUrl::FullyEncoded);
    QUrl there = wanted.url;
    there.setHost(address);
    QNetworkRequest request(there);
    request.setRawHeader("Host", host.toLatin1());
    request.setPeerVerifyName(host); // The certificate has to be the site's.
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Mozilla/5.0 (compatible; Daylayer)"_s);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false); // It has no Host.
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    QNetworkReply* reply = network->get(request);
    reply->setReadBufferSize(wanted.most);
    auto body = std::make_shared<QByteArray>();
    connect(reply, &QNetworkReply::readyRead, this, [reply, body, most = wanted.most] {
        body->append(reply->read(most + 1 - body->size()));
        if (body->size() > most) {
            reply->abort();
        }
    });
    QTimer::singleShot(kTimeout, reply, &QNetworkReply::abort); // For all of it.
    connect(reply, &QNetworkReply::finished, this, [this, network, reply, body, wanted] {
        network->deleteLater(); // The reply is its child.
        if (reply->isOpen()) {  // Not after abort().
            body->append(reply->read(std::max<qint64>(0, wanted.most + 1 - body->size())));
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray location = reply->rawHeader("Location");
        constexpr int kFound = 200;
        constexpr int kMoved = 300;
        constexpr int kWrong = 400;
        if (status >= kMoved && status < kWrong && !location.isEmpty()) {
            Wanted moved = wanted;
            moved.url = wanted.url.resolved(QUrl::fromEncoded(location));
            const bool stays = core::isSameSite(wanted.site, moved.url.host());
            if (++moved.redirects <= kRedirects && stays) {
                look(moved);
                return;
            }
        }
        const bool whole = reply->error() == QNetworkReply::NoError && body->size() <= wanted.most;
        const bool enough = wanted.startIsEnough && body->size() > wanted.most;
        finish(wanted, status == kFound && (whole || enough) ? *body : QByteArray());
    });
}

} // namespace daylayer::app
