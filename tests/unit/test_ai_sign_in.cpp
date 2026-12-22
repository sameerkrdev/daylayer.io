// SPDX-License-Identifier: GPL-3.0-or-later
// Signing in to MCP servers: what is read and what is refused (AI-190, ADR 0030).
#include "core/ai/provider.h"
#include "core/ai/tools/oauth.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>
#include <QUrlQuery>

using namespace daylayer::core;
using namespace daylayer::core::oauth;
using namespace Qt::StringLiterals;

namespace {

constexpr QLatin1StringView kServer("https://mcp.example.com/v1/mcp");
constexpr QLatin1StringView kIssuer("https://login.example.org/tenant");
constexpr auto kNamed = "Bearer realm=\"x, y\", resource_metadata=\"https://a.example/m\", "
                        "error=\"invalid_token\", scope=\"read write\"";

constexpr auto kClient = "{\"client_id\":\"me\",\"client_secret\":\"s\","
                         "\"token_endpoint_auth_method\":\"client_secret_basic\"}";

QByteArray json(const QJsonObject& object) {
    return QJsonDocument(object).toJson();
}

QJsonObject resource() {
    return {{u"resource"_s, kServer},
            {u"authorization_servers"_s, QJsonArray{QString(kIssuer)}},
            {u"scopes_supported"_s, QJsonArray{u"read"_s, u"write"_s}}};
}

QJsonObject issuer() {
    return {{u"issuer"_s, kIssuer},
            {u"authorization_endpoint"_s, u"https://login.example.org/authorize?theme=dark"_s},
            {u"token_endpoint"_s, u"https://tokens.example.org/token"_s},
            {u"registration_endpoint"_s, u"https://login.example.org/register"_s},
            {u"code_challenge_methods_supported"_s, QJsonArray{u"plain"_s, u"S256"_s}}};
}

QJsonObject with(QJsonObject object, const QString& name, const QJsonValue& value) {
    object.insert(name, value);
    return object;
}

QStringList texts(const QList<QUrl>& urls) {
    QStringList result;
    for (const QUrl& url : urls) {
        result.append(url.toString());
    }
    return result;
}

Attempt attempt() {
    return {.client = u"me&you"_s,
            .redirect = u"http://127.0.0.1:4711/callback"_s,
            .state = u"abc"_s,
            .verifier = u"dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk"_s,
            .scope = u"read write"_s,
            .resource = kServer};
}

} // namespace

class TestAiSignIn : public QObject {
    Q_OBJECT

private slots:
    static void theChallengeIsRead() {
        const Challenge challenge = challengeIn(kNamed);
        QCOMPARE(challenge.metadata, u"https://a.example/m"_s);
        QCOMPARE(challenge.scope, u"read write"_s);
        QCOMPARE(challengeIn("Bearer").metadata, QString());
        QCOMPARE(challengeIn("Bearer resource_metadata=https://b.example/m").metadata,
                 u"https://b.example/m"_s);
    }

    static void whereTheServerDescribesItself() {
        const QString place = u"https://mcp.example.com/.well-known/oauth-protected-resource"_s;
        QCOMPARE(texts(resourceAddresses(kServer, {})), (QStringList{place + u"/v1/mcp"_s, place}));
        QCOMPARE(texts(resourceAddresses(u"https://mcp.example.com"_s, {})), QStringList{place});
        QCOMPARE(texts(resourceAddresses(kServer, u"https://mcp.example.com/meta"_s)).constFirst(),
                 u"https://mcp.example.com/meta"_s);
        // Announced elsewhere: not asked.
        for (const QString& other :
             {u"https://evil.example/meta"_s, u"http://mcp.example.com/meta"_s,
              u"https://mcp.example.com:8443/meta"_s, u"https://a@mcp.example.com/meta"_s}) {
            QCOMPARE(resourceAddresses(kServer, other).size(), 2);
        }
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void onlyThisServersDescription() {
        const auto found = resourceIn(json(resource()), kServer);
        QVERIFY(found.has_value());
        // NOLINTBEGIN(bugprone-unchecked-optional-access): QVERIFY ends the test.
        QCOMPARE(found->issuer, QString(kIssuer));
        QCOMPARE(found->scopes, (QStringList{u"read"_s, u"write"_s}));
        // NOLINTEND(bugprone-unchecked-optional-access)
        const auto accepts = [](const QString& name, const QJsonValue& value) {
            return resourceIn(json(with(resource(), name, value)), kServer).has_value();
        };
        QVERIFY(accepts(u"resource"_s, u"https://mcp.example.com"_s));
        QVERIFY(accepts(u"resource"_s, u"https://mcp.example.com/v1/"_s));
        QVERIFY(!accepts(u"resource"_s, u"https://mcp.example.com/v"_s));
        QVERIFY(!accepts(u"resource"_s, u"https://mcp.example.com/v1/mcp/other"_s));
        QVERIFY(!accepts(u"resource"_s, u"https://evil.example/v1/mcp"_s));
        QVERIFY(!accepts(u"resource"_s, u""_s));
        QVERIFY(!accepts(u"authorization_servers"_s, QJsonArray()));
        QVERIFY(!accepts(u"authorization_servers"_s, QJsonArray{u"http://login.example.org"_s}));
        // A server elsewhere has no business with what runs on this computer.
        QVERIFY(!accepts(u"authorization_servers"_s, QJsonArray{u"http://127.0.0.1:631"_s}));
        QVERIFY(!resourceIn("nonsense", kServer));
    }

    static void whereTheIssuerDescribesItself() {
        QCOMPARE(texts(issuerAddresses(kIssuer)),
                 (QStringList{
                     u"https://login.example.org/.well-known/oauth-authorization-server/tenant"_s,
                     u"https://login.example.org/.well-known/openid-configuration/tenant"_s,
                     u"https://login.example.org/tenant/.well-known/openid-configuration"_s}));
        QCOMPARE(issuerAddresses(u"https://login.example.org/"_s).size(), 2);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void onlyAnIssuerThatFits() {
        QVERIFY(issuerIn(json(issuer()), kIssuer).has_value());
        const auto accepts = [](const QString& name, const QJsonValue& value) {
            return issuerIn(json(with(issuer(), name, value)), kIssuer).has_value();
        };
        QVERIFY(accepts(u"registration_endpoint"_s, QJsonValue()));
        QVERIFY(!accepts(u"issuer"_s, u"https://login.example.org/other"_s));
        QVERIFY(!accepts(u"code_challenge_methods_supported"_s, QJsonArray{u"plain"_s}));
        QVERIFY(!accepts(u"code_challenge_methods_supported"_s, QJsonValue()));
        QVERIFY(!accepts(u"token_endpoint"_s, u"http://login.example.org/token"_s));
        QVERIFY(!accepts(u"token_endpoint"_s, u"http://127.0.0.1/token"_s));
        QVERIFY(!accepts(u"token_endpoint"_s, QJsonValue()));
        QVERIFY(!accepts(u"authorization_endpoint"_s, u"javascript:alert(1)"_s));
        QVERIFY(!accepts(u"authorization_endpoint"_s, u"file:///etc/passwd"_s));
        QVERIFY(!accepts(u"registration_endpoint"_s, u"http://login.example.org/register"_s));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void whatTheBrowserOpens() {
        // The example of RFC 7636, appendix B.
        QCOMPARE(challengeOf(attempt().verifier), u"E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM"_s);
        const auto who = issuerIn(json(issuer()), kIssuer);
        QVERIFY(who.has_value());
        // NOLINTNEXTLINE(bugprone-unchecked-optional-access): QVERIFY ends the test.
        const QUrl url = signInUrl(*who, attempt());
        QCOMPARE(url.host(), u"login.example.org"_s);
        const QUrlQuery query(url);
        const auto value = [&query](const QString& name) {
            return query.queryItemValue(name, QUrl::FullyDecoded);
        };
        QCOMPARE(value(u"theme"_s), u"dark"_s);
        QCOMPARE(value(u"client_id"_s), u"me&you"_s);
        QCOMPARE(value(u"redirect_uri"_s), attempt().redirect);
        QCOMPARE(value(u"code_challenge_method"_s), u"S256"_s);
        QCOMPARE(value(u"scope"_s), u"read write"_s);
        QCOMPARE(value(u"resource"_s), QString(kServer));
        QVERIFY(!url.toString().contains(attempt().verifier));
        QVERIFY(randomText().size() >= 43 && randomText().size() <= 128); // As RFC 7636 wants.
        QVERIFY(randomText() != randomText());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void whatTheBrowserBringsBack() {
        Issuer who{.name = kIssuer};
        const auto read = [&who](const QByteArray& line) {
            return redirectIn(line, attempt(), who);
        };
        const Redirect good = read("GET /callback?code=a%2Bb&state=abc HTTP/1.1");
        QVERIFY(good.ours);
        QCOMPARE(good.code, u"a+b"_s);
        for (const char* other :
             {"GET /callback?code=x&state=abd HTTP/1.1", "GET /callback?code=x HTTP/1.1",
              "GET /favicon.ico?state=abc HTTP/1.1", "POST /callback?code=x&state=abc HTTP/1.1",
              "GET //evil.example/callback?code=x&state=abc HTTP/1.1", "nonsense", ""}) {
            QVERIFY2(!read(other).ours, other);
        }
        QCOMPARE(read("GET /callback?error=access_denied&state=abc HTTP/1.1").problem,
                 u"access_denied"_s);
        QCOMPARE(read("GET /callback?error=%3Cb%3E&state=abc HTTP/1.1").problem, u"no_code"_s);
        QCOMPARE(read("GET /callback?code=x&state=abc&iss=https%3A%2F%2Fevil HTTP/1.1").problem,
                 u"wrong_issuer"_s);
        who.named = true;
        QCOMPARE(read("GET /callback?code=x&state=abc HTTP/1.1").problem, u"wrong_issuer"_s);
        // Before there is a state, nothing is ours.
        QVERIFY(!redirectIn("GET /callback?code=x&state= HTTP/1.1",
                            {.redirect = attempt().redirect}, who)
                     .ours);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void tokens() {
        const QDateTime now = QDateTime::currentDateTime();
        Grant grant{.address = kServer,
                    .token = u"https://tokens.example.org/token"_s,
                    .resource = kServer,
                    .client = {.id = u"me"_s}};
        const QJsonObject reply{{u"access_token"_s, u"t1"_s},
                                {u"token_type"_s, u"bearer"_s},
                                {u"refresh_token"_s, u"r1"_s},
                                {u"expires_in"_s, 3600}};
        QVERIFY(takeTokens(grant, json(reply), now));
        QVERIFY(!isOld(grant, now));
        QVERIFY(isOld(grant, now.addSecs(3590)));
        const auto kept = grantOf(grantText(grant), kServer);
        QVERIFY(kept.has_value());
        // NOLINTNEXTLINE(bugprone-unchecked-optional-access): QVERIFY ends the test.
        QCOMPARE(kept->refresh, u"r1"_s);
        QVERIFY(!grantOf(grantText(grant), u"https://other.example/mcp"_s));
        QVERIFY(!grantOf({}, {}));
        // Without a new refresh token the old one stays; without an end it is not old.
        QVERIFY(takeTokens(
            grant, json(QJsonObject{{u"access_token"_s, u"t2"_s}, {u"token_type"_s, u"Bearer"_s}}),
            now));
        QCOMPARE(grant.refresh, u"r1"_s);
        QVERIFY(!isOld(grant, now.addYears(1)));
        QVERIFY(!takeTokens(grant, json(with(reply, u"token_type"_s, u"mac"_s)), now));
        QVERIFY(!takeTokens(grant, json(with(reply, u"access_token"_s, u"a\r\nX: b"_s)), now));
        QCOMPARE(grant.access, u"t2"_s);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void whatTheIssuerIsAsked() {
        const TokenRequest code = codeRequest(attempt(), {.id = u"me"_s}, u"a b"_s);
        QVERIFY(code.body.startsWith("grant_type=authorization_code&code=a%20b&"));
        QVERIFY(code.body.contains("&code_verifier=dBjf"));
        QVERIFY(code.body.contains("&resource=https%3A%2F%2Fmcp.example.com%2Fv1%2Fmcp"));
        QVERIFY(code.body.endsWith("&client_id=me"));
        QVERIFY(code.authorization.isEmpty());
        const auto client = clientIn(kClient);
        QVERIFY(client.has_value());
        // NOLINTNEXTLINE(bugprone-unchecked-optional-access): QVERIFY ends the test.
        const TokenRequest basic = codeRequest(attempt(), *client, u"x"_s);
        QCOMPARE(basic.authorization, "Basic " + QByteArray("me:s").toBase64());
        QVERIFY(!basic.body.contains("client_secret"));
        QVERIFY(!clientIn("{}"));
        QVERIFY(registration(attempt().redirect).contains("127.0.0.1:4711"));
    }

    static void claudeCode() {
        QVERIFY(isOldClaude(u"2.1.168 (Claude Code)"_s));
        QVERIFY(!isOldClaude(u"2.1.169 (Claude Code)"_s));
        QVERIFY(!isOldClaude(u"3.0.0"_s));
        QVERIFY(!isOldClaude(u"what?"_s));
        QCOMPARE(npmPrefixIn("a=b\n prefix = ~/npm\n", u"/home/me"_s), u"/home/me/npm"_s);
        QCOMPARE(npmPrefixIn("prefix=\"${HOME}/x\"", u"/home/me"_s), u"/home/me/x"_s);
        QCOMPARE(npmPrefixIn("registry=x", u"/home/me"_s), QString());
    }
};

QTEST_GUILESS_MAIN(TestAiSignIn)
#include "test_ai_sign_in.moc"
