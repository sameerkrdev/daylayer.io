// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <optional>

// Signing in to an MCP server in the browser (AI-190, ADR 0030): OAuth 2.1 as the MCP
// specification of 2025-06-18 asks for it. Only what is read, checked and written; nothing here
// contacts anyone. What a server says is not trusted: whatever does not fit gives nothing.
namespace daylayer::core::oauth {

// What a server that wants a sign-in says in its WWW-Authenticate header.
struct Challenge {
    QString metadata{}; // The address of what describes it.
    QString scope{};
};
[[nodiscard]] Challenge challengeIn(const QByteArray& header);

// Where the server at `address` may describe itself (RFC 9728), the best first. `announced` is
// used only when it is on the same server.
[[nodiscard]] QList<QUrl> resourceAddresses(const QString& address, const QString& announced);

struct Resource {
    QString name{}; // What the tokens are for.
    QString issuer{};
    QStringList scopes{};
};
// Nothing when it describes another server than the one at `address`.
[[nodiscard]] std::optional<Resource> resourceIn(const QByteArray& json, const QString& address);

// Where the issuer may describe itself (RFC 8414 and OpenID Connect), the best first.
[[nodiscard]] QList<QUrl> issuerAddresses(const QString& issuer);

struct Issuer {
    QString name{};
    QString signIn{};   // authorization_endpoint
    QString token{};    // token_endpoint
    QString registry{}; // registration_endpoint; empty for none.
    bool named = false; // It puts its name in the redirect (RFC 9207).
};
// Nothing when it is another issuer, has no PKCE with S256 or has an address without https.
[[nodiscard]] std::optional<Issuer> issuerIn(const QByteArray& json, const QString& issuer);

// Random and long enough for the state and for PKCE's verifier.
[[nodiscard]] QString randomText();
[[nodiscard]] QString challengeOf(const QString& verifier);

// How Daylayer is known to an issuer.
struct Client {
    QString id{};
    QString secret{};   // Only when the issuer gave one in a registration.
    bool basic = false; // The secret goes in a header, not in the text.
};
[[nodiscard]] QByteArray registration(const QString& redirect);
[[nodiscard]] std::optional<Client> clientIn(const QByteArray& json);

// One sign-in on its way.
struct Attempt {
    QString client{};
    QString redirect{};
    QString state{};
    QString verifier{};
    QString scope{};
    QString resource{};
};
[[nodiscard]] QUrl signInUrl(const Issuer& issuer, const Attempt& attempt);

// What the browser brought back.
struct Redirect {
    bool ours = false; // Of this attempt; anything else is to be ignored.
    QString code{};
    QString problem{}; // The issuer's own word for it, such as "access_denied".
};
// `request` is the first line of the HTTP request.
[[nodiscard]] Redirect redirectIn(const QByteArray& request, const Attempt& attempt,
                                  const Issuer& issuer);

// What is kept in the keyring for one server, and used for no other.
struct Grant {
    QString address{}; // The server's.
    QString token{};   // Where it is renewed.
    QString resource{};
    Client client{};
    QString access{};
    QString refresh{};
    QDateTime until{}; // Invalid when the issuer did not say.
};
[[nodiscard]] QString grantText(const Grant& grant);
// Nothing when it is for another address.
[[nodiscard]] std::optional<Grant> grantOf(const QString& text, const QString& address);
// Whether it should be renewed before it is used.
[[nodiscard]] bool isOld(const Grant& grant, const QDateTime& now);

struct TokenRequest {
    QByteArray body{};
    QByteArray authorization{}; // Empty when there is none.
};
[[nodiscard]] TokenRequest codeRequest(const Attempt& attempt, const Client& client,
                                       const QString& code);
[[nodiscard]] TokenRequest refreshRequest(const Grant& grant);
// Puts the tokens of a reply into `grant`; a refresh token that is not in it stays. False when
// there is none.
[[nodiscard]] bool takeTokens(Grant& grant, const QByteArray& json, const QDateTime& now);

} // namespace daylayer::core::oauth
