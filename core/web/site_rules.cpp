// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/web/site_rules.h"

#include <QHash>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QUrlQuery>

#include <algorithm>
#include <span>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

QString withoutWww(QString host) {
    host = host.toLower();
    while (host.endsWith(u'.')) {
        host.chop(1);
    }
    return host.startsWith(u"www.") ? host.sliced(4) : host;
}

// Long and with letters and digits mixed, as tokens are and words are not.
bool looksLikeToken(const QString& value) {
    constexpr qsizetype kLong = 20;
    static const QRegularExpression digit(u"[0-9]"_s);
    static const QRegularExpression letter(u"[A-Za-z]"_s);
    static const QRegularExpression words(u"^[a-z0-9]{1,14}(?:[-_.][a-z0-9]{1,14})+$"_s,
                                          QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression uuid(u"^[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}$"_s,
                                         QRegularExpression::CaseInsensitiveOption);
    return uuid.match(value).hasMatch() ||
           (value.size() >= kLong && value.contains(digit) && value.contains(letter) &&
            !words.match(value).hasMatch());
}

QHash<QString, QString> attributesOf(const QString& tag) {
    static const QRegularExpression pattern(
        uR"x(([a-zA-Z:-]{1,40})\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'>]+)))x"_s);
    QHash<QString, QString> result;
    for (const QRegularExpressionMatch& match : pattern.globalMatch(tag)) {
        result.insert(match.captured(1).toLower(),
                      match.captured(2) + match.captured(3) + match.captured(4));
    }
    return result;
}

// The few that titles and addresses have; the rest stays as it is written.
QString withoutEntities(QString text) {
    static const QRegularExpression number(u"&#(x[0-9a-fA-F]{1,6}|[0-9]{1,7});"_s);
    qsizetype from = 0;
    for (auto match = number.match(text); match.hasMatch(); match = number.match(text, from)) {
        const QString digits = match.captured(1);
        const char32_t code =
            digits.startsWith(u'x') ? digits.sliced(1).toUInt(nullptr, 16) : digits.toUInt();
        const bool shown = code >= 0x20 && code <= 0x10FFFF && (code < 0xD800 || code > 0xDFFF);
        const QString character = shown ? QString::fromUcs4(&code, 1) : QString();
        text.replace(match.capturedStart(), match.capturedLength(), character);
        from = match.capturedStart() + character.size();
    }
    return text.replace(u"&quot;"_s, u"\""_s)
        .replace(u"&apos;"_s, u"'"_s)
        .replace(u"&nbsp;"_s, u" "_s)
        .replace(u"&lt;"_s, u"<"_s)
        .replace(u"&gt;"_s, u">"_s)
        .replace(u"&amp;"_s, u"&"_s); // Last: "&amp;lt;" is "&lt;".
}

QString titleOf(const QString& text) {
    constexpr qsizetype kLongest = 200;
    static const QRegularExpression hidden(u"[\\p{Cc}\\p{Cf}]"_s);
    return withoutEntities(text).replace(hidden, u" "_s).simplified().left(kLongest);
}

} // namespace

bool mayFetch(const QUrl& url) {
    static const QRegularExpression name(
        u"^(?=.{4,253}$)(?:[a-z0-9-]{1,63}\\.)+[a-z][a-z0-9-]*$"_s);
    static const QRegularExpression local(
        u"\\.(?:local|localhost|localdomain|internal|intranet|lan|home|corp|private|test|invalid|"
        "example|onion|arpa)$"_s);
    const QString host = url.host(QUrl::FullyEncoded).toLower(); // Punycode for other letters.
    return url.isValid() && url.scheme() == u"https" && url.userInfo().isEmpty() &&
           (url.port() == -1 || url.port() == 443) && name.match(host).hasMatch() &&
           !local.match(host).hasMatch();
}

bool looksPrivate(const QUrl& url) {
    static const QRegularExpression words(
        u"(?:^|[^a-z])(?:token|key|apikey|code|auth|oauth|sig|signature|session|sid|pass|password|"
        "pwd|secret|otp|reset|invite|invitation|confirm|confirmation|verify|verification|activate|"
        "unsubscribe|login|logout|signin|signout|magic|delete|approve|accept|download|share|"
        "sharing)(?:[^a-z]|$)"_s,
        QRegularExpression::CaseInsensitiveOption);
    const QString path = url.path(QUrl::FullyDecoded);
    const QList<std::pair<QString, QString>> values = QUrlQuery(url).queryItems(QUrl::FullyDecoded);
    const QStringList parts = path.split(u'/');
    return !url.userInfo().isEmpty() || words.match(path).hasMatch() ||
           std::ranges::any_of(parts, looksLikeToken) ||
           std::ranges::any_of(values, [](const std::pair<QString, QString>& value) {
               return words.match(value.first).hasMatch() || looksLikeToken(value.second);
           });
}

bool isSameSite(const QString& host, const QString& other) {
    const QString site = withoutWww(host);
    const QString there = withoutWww(other);
    return !site.isEmpty() && (there == site || there.endsWith(u'.' + site));
}

bool isPublicAddress(const std::array<quint8, 16>& address) {
    const auto a = [&address](std::size_t at) { return address.at(at); };
    static constexpr std::array<quint8, 12> kMapped{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF};
    if (std::ranges::equal(std::span(address).first<12>(), kMapped)) {
        const quint8 first = a(12);
        const quint8 second = a(13);
        const quint8 third = a(14);
        const bool special =
            first == 0 || first == 10 || first == 127 || first >= 224 || // Also multicast.
            (first == 100 && second >= 64 && second < 128) ||            // Shared by providers.
            (first == 169 && second == 254) ||                           // Link-local.
            (first == 172 && second >= 16 && second < 32) ||
            (first == 192 && (second == 168 || (second == 0 && (third == 0 || third == 2)) ||
                              (second == 88 && third == 99))) ||
            (first == 198 && (second == 18 || second == 19 || (second == 51 && third == 100))) ||
            (first == 203 && second == 0 && third == 113);
        return !special;
    }
    // 2000::/3 is what is given out.
    const bool special = (a(0) == 0x20 && a(1) == 0x01 && a(2) < 0x02) || // Teredo and others.
                         (a(0) == 0x20 && a(1) == 0x01 && a(2) == 0x0D && a(3) == 0xB8) ||
                         (a(0) == 0x20 && a(1) == 0x02) || // 6to4.
                         (a(0) == 0x3F && a(1) == 0xFF && a(2) < 0x10);
    return (a(0) & 0xE0) == 0x20 && !special;
}

PageFacts pageFacts(const QByteArray& html, const QUrl& url) {
    constexpr qsizetype kRead = qsizetype{256} * 1024;
    const QByteArray start = html.first(std::min(html.size(), kRead));
    QStringDecoder decoder = QStringDecoder::decoderForHtml(start);
    QString text = decoder.isValid() ? QString(decoder.decode(start)) : QString::fromUtf8(start);
    if (const qsizetype end = text.indexOf(u"</head"_s, 0, Qt::CaseInsensitive); end >= 0) {
        text.truncate(end);
    }
    PageFacts facts;
    const auto addressOf = [&url](const QString& link) {
        const QUrl found = url.resolved(QUrl(withoutEntities(link).trimmed()));
        return mayFetch(found) && isSameSite(url.host(), found.host()) ? found : QUrl();
    };
    static const QRegularExpression title(u"<title[^>]*>([^<]*)"_s,
                                          QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tag(u"<(meta|link)\\s([^>]{1,4000})>"_s,
                                        QRegularExpression::CaseInsensitiveOption);
    facts.title = titleOf(title.match(text).captured(1));
    for (const QRegularExpressionMatch& match : tag.globalMatch(text)) {
        const QHash<QString, QString> attributes = attributesOf(match.captured(2));
        if (match.captured(1).compare(u"link", Qt::CaseInsensitive) == 0) {
            const QStringList kinds = attributes.value(u"rel"_s).toLower().split(u' ');
            const QUrl icon = addressOf(attributes.value(u"href"_s));
            if ((kinds.contains(u"icon"_s) || kinds.contains(u"apple-touch-icon"_s)) &&
                icon.isValid() && !attributes.value(u"href"_s).isEmpty()) {
                facts.icons.append(icon);
            }
            continue;
        }
        const QString name =
            (attributes.value(u"property"_s) + attributes.value(u"name"_s)).toLower();
        const QString content = attributes.value(u"content"_s);
        if (name == u"og:title" && !titleOf(content).isEmpty()) {
            facts.title = titleOf(content);
        } else if ((name == u"og:image" || name == u"twitter:image") && facts.picture.isEmpty() &&
                   !content.isEmpty()) {
            facts.picture = addressOf(content);
        }
    }
    return facts;
}

} // namespace daylayer::core
