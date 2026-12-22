// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/tools/oauth.h"

#include "core/ai/provider.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QUrlQuery>

#include <algorithm>
#include <utility>

namespace daylayer::core::oauth {

using namespace Qt::StringLiterals;

namespace {

constexpr auto kNoPadding = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;
constexpr qsizetype kMaxToken = 16'000;

QString withoutSlash(QString text) {
    while (text.endsWith(u'/')) {
        text.chop(1);
    }
    return text;
}

QString pathOf(const QUrl& url) {
    return withoutSlash(url.path(QUrl::FullyEncoded));
}

bool sameServer(const QUrl& one, const QUrl& other) {
    const auto port = [](const QUrl& url) { return url.port(url.scheme() == u"https" ? 443 : 80); };
    return one.scheme() == other.scheme() && one.host() == other.host() && port(one) == port(other);
}

QUrl at(const QUrl& server, const QString& path) {
    QUrl url = server;
    url.setPath(path, QUrl::TolerantMode);
    return url;
}

// An address of the issuer: https, or on this computer when the issuer is there too.
bool isEndpoint(const QString& address, const QUrl& issuer) {
    QUrl url(address, QUrl::StrictMode);
    url.setQuery(QString()); // It may have one.
    return isAllowedAddress(url.toString(QUrl::FullyEncoded)) &&
           (!isLoopback(url) || isLoopback(issuer));
}

// Fields as a form sends them.
QByteArray form(const QList<std::pair<QString, QString>>& fields) {
    QByteArray result;
    for (const auto& [name, value] : fields) {
        if (value.isEmpty()) {
            continue;
        }
        if (!result.isEmpty()) {
            result += '&';
        }
        result += QUrl::toPercentEncoding(name) + '=' + QUrl::toPercentEncoding(value);
    }
    return result;
}

// Fits in a header: visible ASCII, no line breaks.
bool isToken(const QString& text) {
    return !text.isEmpty() && text.size() <= kMaxToken &&
           std::ranges::all_of(text, [](QChar c) { return c > u' ' && c < u'\x7f'; });
}

TokenRequest withClient(QList<std::pair<QString, QString>> fields, const Client& client) {
    if (client.basic) {
        const QByteArray pair =
            QUrl::toPercentEncoding(client.id) + ':' + QUrl::toPercentEncoding(client.secret);
        return {.body = form(fields), .authorization = "Basic " + pair.toBase64()};
    }
    fields.append({u"client_id"_s, client.id});
    fields.append({u"client_secret"_s, client.secret});
    return {.body = form(fields), .authorization = {}};
}

} // namespace

Challenge challengeIn(const QByteArray& header) {
    const QString text = QString::fromLatin1(header);
    const auto value = [&text](const QString& name) {
        const QRegularExpression pattern(
            uR"~((?:^|[\s,])%1\s*=\s*(?:"([^"]*)"|([^\s,"]+)))~"_s.arg(name),
            QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch match = pattern.match(text);
        return match.captured(1) + match.captured(2);
    };
    return {.metadata = value(u"resource_metadata"_s), .scope = value(u"scope"_s)};
}

QList<QUrl> resourceAddresses(const QString& address, const QString& announced) {
    const QUrl server(address);
    QList<QUrl> result;
    if (const QUrl url(announced, QUrl::StrictMode);
        url.isValid() && url.userInfo().isEmpty() && !url.isRelative() && sameServer(url, server)) {
        result.append(url);
    }
    const QString place = u"/.well-known/oauth-protected-resource"_s;
    for (const QString& path : {place + pathOf(server), place}) {
        if (const QUrl url = at(server, path); !result.contains(url)) {
            result.append(url);
        }
    }
    return result;
}

std::optional<Resource> resourceIn(const QByteArray& json, const QString& address) {
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QUrl server(address);
    const QString name = root.value(u"resource"_s).toString();
    const QUrl resource(name, QUrl::StrictMode);
    // The server itself, or a folder that it is in: many name only their origin.
    const QString path = pathOf(server);
    const QString above = pathOf(resource);
    if (!resource.isValid() || !sameServer(resource, server) || resource.hasFragment() ||
        (path != above && !path.startsWith(above + u'/'))) {
        return std::nullopt;
    }
    std::optional<Resource> result =
        Resource{.name = name,
                 .issuer = root.value(u"authorization_servers"_s).toArray().at(0).toString(),
                 .scopes = root.value(u"scopes_supported"_s).toVariant().toStringList()};
    const QUrl issuer(result->issuer);
    if (!isAllowedAddress(result->issuer) || (isLoopback(issuer) && !isLoopback(server))) {
        result.reset();
    }
    return result;
}

QList<QUrl> issuerAddresses(const QString& issuer) {
    const QUrl url(issuer);
    const QString path = pathOf(url);
    const QString oauth = u"/.well-known/oauth-authorization-server"_s;
    const QString openId = u"/.well-known/openid-configuration"_s;
    if (path.isEmpty()) {
        return {at(url, oauth), at(url, openId)};
    }
    return {at(url, oauth + path), at(url, openId + path), at(url, path + openId)};
}

std::optional<Issuer> issuerIn(const QByteArray& json, const QString& issuer) {
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const auto text = [&root](const QString& name) { return root.value(name).toString(); };
    const QUrl own(issuer);
    if (withoutSlash(text(u"issuer"_s)) != withoutSlash(issuer) ||
        !root.value(u"code_challenge_methods_supported"_s).toArray().contains(u"S256"_s)) {
        return std::nullopt;
    }
    std::optional<Issuer> result =
        Issuer{.name = text(u"issuer"_s),
               .signIn = text(u"authorization_endpoint"_s),
               .token = text(u"token_endpoint"_s),
               .registry = text(u"registration_endpoint"_s),
               .named = root.value(u"authorization_response_iss_parameter_supported"_s).toBool()};
    if (!isEndpoint(result->signIn, own) || !isEndpoint(result->token, own) ||
        (!result->registry.isEmpty() && !isEndpoint(result->registry, own))) {
        result.reset();
    }
    return result;
}

QString randomText() {
    QString text;
    for (int i = 0; i < 4; ++i) {
        text +=
            QString::number(QRandomGenerator::system()->generate64(), 16).rightJustified(16, u'0');
    }
    return text;
}

QString challengeOf(const QString& verifier) {
    return QString::fromLatin1(
        QCryptographicHash::hash(verifier.toLatin1(), QCryptographicHash::Sha256)
            .toBase64(kNoPadding));
}

QByteArray registration(const QString& redirect) {
    return QJsonDocument(QJsonObject{{u"client_name"_s, u"Daylayer"_s},
                                     {u"redirect_uris"_s, QJsonArray{redirect}},
                                     {u"grant_types"_s,
                                      QJsonArray{u"authorization_code"_s, u"refresh_token"_s}},
                                     {u"response_types"_s, QJsonArray{u"code"_s}},
                                     {u"token_endpoint_auth_method"_s, u"none"_s}})
        .toJson(QJsonDocument::Compact);
}

std::optional<Client> clientIn(const QByteArray& json) {
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QString way = root.value(u"token_endpoint_auth_method"_s).toString();
    Client result{.id = root.value(u"client_id"_s).toString()};
    if (way != u"none") {
        result.secret = root.value(u"client_secret"_s).toString();
        result.basic = way == u"client_secret_basic" && !result.secret.isEmpty();
    }
    return result.id.isEmpty() ? std::nullopt : std::optional(result);
}

QUrl signInUrl(const Issuer& issuer, const Attempt& attempt) {
    QUrl url(issuer.signIn);
    const QString before = url.query(QUrl::FullyEncoded);
    const QByteArray fields = form({{u"response_type"_s, u"code"_s},
                                    {u"client_id"_s, attempt.client},
                                    {u"redirect_uri"_s, attempt.redirect},
                                    {u"state"_s, attempt.state},
                                    {u"code_challenge"_s, challengeOf(attempt.verifier)},
                                    {u"code_challenge_method"_s, u"S256"_s},
                                    {u"scope"_s, attempt.scope},
                                    {u"resource"_s, attempt.resource}});
    url.setQuery((before.isEmpty() ? QString() : before + u'&') + QString::fromLatin1(fields));
    return url;
}

Redirect redirectIn(const QByteArray& request, const Attempt& attempt, const Issuer& issuer) {
    const QList<QByteArray> parts = request.trimmed().split(' ');
    if (parts.size() != 3 || parts.at(0) != "GET") {
        return {};
    }
    const QUrl url = QUrl(attempt.redirect).resolved(QUrl(QString::fromLatin1(parts.at(1))));
    const QUrlQuery query(url);
    const auto value = [&query](const QString& name) {
        return query.queryItemValue(name, QUrl::FullyDecoded);
    };
    if (url.adjusted(QUrl::RemoveQuery | QUrl::RemoveFragment) != QUrl(attempt.redirect) ||
        attempt.state.isEmpty() || value(u"state"_s) != attempt.state) {
        return {};
    }
    // From another issuer than the one that was asked (RFC 9207).
    const QString from = value(u"iss"_s);
    if ((issuer.named || !from.isEmpty()) && from != issuer.name) {
        return {.ours = true, .code = {}, .problem = u"wrong_issuer"_s};
    }
    static const QRegularExpression kWord(u"^[a-z_]{1,60}$"_s);
    const QString error = value(u"error"_s);
    const QString code = value(u"code"_s);
    if (!error.isEmpty() || code.isEmpty()) {
        return {.ours = true,
                .code = {},
                .problem = kWord.match(error).hasMatch() ? error : u"no_code"_s};
    }
    return {.ours = true, .code = code, .problem = {}};
}

QString grantText(const Grant& grant) {
    return QString::fromUtf8(
        QJsonDocument(QJsonObject{{u"address"_s, grant.address},
                                  {u"token"_s, grant.token},
                                  {u"resource"_s, grant.resource},
                                  {u"client"_s, grant.client.id},
                                  {u"secret"_s, grant.client.secret},
                                  {u"basic"_s, grant.client.basic},
                                  {u"access"_s, grant.access},
                                  {u"refresh"_s, grant.refresh},
                                  {u"until"_s, grant.until.toUTC().toString(Qt::ISODate)}})
            .toJson(QJsonDocument::Compact));
}

std::optional<Grant> grantOf(const QString& text, const QString& address) {
    const QJsonObject root = QJsonDocument::fromJson(text.toUtf8()).object();
    const auto value = [&root](const QString& name) { return root.value(name).toString(); };
    std::optional<Grant> grant =
        Grant{.address = value(u"address"_s),
              .token = value(u"token"_s),
              .resource = value(u"resource"_s),
              .client = {.id = value(u"client"_s),
                         .secret = value(u"secret"_s),
                         .basic = root.value(u"basic"_s).toBool()},
              .access = value(u"access"_s),
              .refresh = value(u"refresh"_s),
              .until = QDateTime::fromString(value(u"until"_s), Qt::ISODate)};
    if (address.isEmpty() || grant->address != address || !isToken(grant->access)) {
        grant.reset();
    }
    return grant;
}

bool isOld(const Grant& grant, const QDateTime& now) {
    constexpr int kEarly = 60; // Seconds; the clocks of two computers differ.
    return grant.until.isValid() && now.addSecs(kEarly) >= grant.until;
}

TokenRequest codeRequest(const Attempt& attempt, const Client& client, const QString& code) {
    return withClient({{u"grant_type"_s, u"authorization_code"_s},
                       {u"code"_s, code},
                       {u"redirect_uri"_s, attempt.redirect},
                       {u"code_verifier"_s, attempt.verifier},
                       {u"resource"_s, attempt.resource}},
                      client);
}

TokenRequest refreshRequest(const Grant& grant) {
    return withClient({{u"grant_type"_s, u"refresh_token"_s},
                       {u"refresh_token"_s, grant.refresh},
                       {u"resource"_s, grant.resource}},
                      grant.client);
}

bool takeTokens(Grant& grant, const QByteArray& json, const QDateTime& now) {
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QString access = root.value(u"access_token"_s).toString();
    const QString type = root.value(u"token_type"_s).toString();
    if (!isToken(access) || type.compare(u"bearer", Qt::CaseInsensitive) != 0) {
        return false;
    }
    grant.access = access;
    if (const QString refresh = root.value(u"refresh_token"_s).toString(); !refresh.isEmpty()) {
        grant.refresh = refresh;
    }
    const qint64 seconds = root.value(u"expires_in"_s).toVariant().toLongLong();
    grant.until = seconds > 0 ? now.addSecs(seconds) : QDateTime();
    return true;
}

} // namespace daylayer::core::oauth
