// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/web/site_rules.h"

#include <QTest>

#include <algorithm>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

std::array<quint8, 16> v4(quint8 a, quint8 b, quint8 c, quint8 d) {
    return {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF, a, b, c, d};
}

std::array<quint8, 16> v6(const char* hex) {
    std::array<quint8, 16> result{};
    const QByteArray bytes = QByteArray::fromHex(hex);
    std::ranges::copy(bytes, result.begin());
    return result;
}

} // namespace

class TestSiteRules : public QObject {
    Q_OBJECT

private slots:
    static void fetchesOnlyPublicSites() {
        QVERIFY(mayFetch(QUrl(u"https://daylayer.io/a?b=c"_s)));
        QVERIFY(mayFetch(QUrl(u"https://www.bücher.de"_s)));
        for (const QString& url :
             {u"http://daylayer.io"_s, u"https://ann:x@daylayer.io"_s,
              u"https://daylayer.io:8443"_s, u"https://localhost"_s, u"https://router"_s,
              u"https://nas.local/"_s, u"https://192.168.1.1/"_s, u"https://2130706433/"_s,
              u"https://0x7f.1/"_s, u"https://[::1]/"_s, u"https://a.localhost/"_s,
              u"file:///etc/passwd"_s, QString()}) {
            QVERIFY2(!mayFetch(QUrl(url)), qPrintable(url));
        }
    }

    static void leavesPrivateLinksAlone() {
        for (const QString& url :
             {u"https://github.com/torvalds/linux"_s,
              u"https://www.youtube.com/watch?v=dQw4w9WgXcQ"_s,
              u"https://a.com/2026/a-long-title-of-10-words-in-an-address"_s}) {
            QVERIFY2(!looksPrivate(QUrl(url)), qPrintable(url));
        }
        for (const QString& url :
             {u"https://a.com/reset?u=1"_s, u"https://a.com/x?token=1"_s,
              u"https://a.com/x?id=8f14e45fceea167a5a36dedd4bea2543"_s,
              u"https://docs.a.com/d/1BxiMVs0XRA5nFMdKvBdBZjgmUUqptlbs74/edit"_s,
              u"https://a.com/f/123e4567-e89b-12d3-a456-426614174000"_s,
              u"https://a.com/unsubscribe/7"_s}) {
            QVERIFY2(looksPrivate(QUrl(url)), qPrintable(url));
        }
    }

    static void knowsTheSite() {
        QVERIFY(isSameSite(u"www.a.com"_s, u"a.com"_s));
        QVERIFY(isSameSite(u"a.com"_s, u"img.A.com"_s));
        QVERIFY(!isSameSite(u"a.com"_s, u"ba.com"_s));
        QVERIFY(!isSameSite(u"img.a.com"_s, u"a.com"_s));
        QVERIFY(!isSameSite({}, {}));
    }

    static void knowsPublicAddresses() {
        for (const auto& address : {v4(8, 8, 8, 8), v4(172, 32, 0, 1), v4(192, 0, 78, 1),
                                    v6("2606470047000000000000006810846e")}) {
            QVERIFY(isPublicAddress(address));
        }
        for (const auto& address :
             {v4(127, 0, 0, 1), v4(10, 1, 2, 3), v4(192, 168, 0, 1), v4(172, 16, 0, 1),
              v4(169, 254, 169, 254), v4(100, 64, 0, 1), v4(0, 0, 0, 0), v4(224, 0, 0, 1),
              v4(255, 255, 255, 255), v6("00000000000000000000000000000001"), v6("00"),
              v6("fe800000000000000000000000000001"), v6("fd000000000000000000000000000001"),
              v6("0064ff9b0000000000000000c0a80001"), v6("2002c0a8000100000000000000000001"),
              v6("20010000000000000000000000000001"), v6("20010db8000000000000000000000001")}) {
            QVERIFY(!isPublicAddress(address));
        }
    }

    static void readsPages() {
        const QUrl url(u"https://www.a.com/b/"_s);
        const PageFacts facts =
            pageFacts("<html><head><title>\n One &amp; two </title>"
                      "<meta property=\"og:image\" content='pic.png?a=1&amp;b=2'>"
                      "<link rel=\"shortcut icon\" href=/i.ico>"
                      "<link rel=icon href=\"https://other.com/i.png\"></head>"
                      "<body><meta property=\"og:title\" content=\"No\"></body>",
                      url);
        QCOMPARE(facts.title, u"One & two"_s);
        QCOMPARE(facts.picture, QUrl(u"https://www.a.com/b/pic.png?a=1&b=2"_s));
        QCOMPARE(facts.icons, QList<QUrl>{QUrl(u"https://www.a.com/i.ico"_s)});
        const PageFacts other = pageFacts(
            "<meta name=\"og:title\" content=\"&#x54;itle\">"
            "<meta property=\"og:image\" content=\"http://127.0.0.1/x.png\"><title>Old</title>",
            url);
        QCOMPARE(other.title, u"Title"_s);
        QVERIFY(other.picture.isEmpty());
        QVERIFY(pageFacts("\xFF\x00<title", url).title.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestSiteRules)
#include "test_site_rules.moc"
