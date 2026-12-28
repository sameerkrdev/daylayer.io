// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/attachment.h"
#include "core/browser/browser_message.h"
#include "core/browser/browser_setup.h"

#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

#include <cstring>

using namespace daylayer::core;
using namespace Qt::StringLiterals;
using Type = BrowserMessage::Type;

namespace {

QByteArray json(const QJsonObject& object) {
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QJsonObject with(QJsonObject object, const QString& name, const QJsonValue& value) {
    object.insert(name, value);
    return object;
}

QJsonObject without(QJsonObject object, const QString& name) {
    object.remove(name);
    return object;
}

QJsonObject tab() {
    return {{u"id"_s, 7},
            {u"window"_s, 2},
            {u"title"_s, u"A\n title"_s},
            {u"url"_s, u"https://example.org/"_s},
            {u"front"_s, true},
            {u"used"_s, qint64{1'766'400'000'000}}};
}

QJsonObject tabs(const QJsonObject& one) {
    return {{u"type"_s, u"tabs"_s}, {u"request"_s, 3}, {u"tabs"_s, QJsonArray{one}}};
}

QJsonObject page() {
    return {{u"type"_s, u"page"_s},  {u"request"_s, 0},
            {u"title"_s, u"T"_s},    {u"url"_s, u"https://example.org/"_s},
            {u"text"_s, u"Words"_s}, {u"selection"_s, true}};
}

QStringList sitesOf(const QJsonObject& message) {
    return message.value(u"sites"_s).toVariant().toStringList();
}

} // namespace

class TestBrowser : public QObject {
    Q_OBJECT

private slots:
    static void framesComeInPieces() {
        const QByteArray first = BrowserFrames::framed({{u"a"_s, 1}});
        const QByteArray second = BrowserFrames::framed({{u"b"_s, u"ü"_s}});
        const QByteArray all = first + second;
        BrowserFrames frames;
        QList<QByteArray> got;
        for (const char byte : all) {
            frames.add(QByteArray(1, byte));
            while (const auto message = frames.next()) {
                got.append(*message);
            }
        }
        QCOMPARE(got, (QList<QByteArray>{first.sliced(4), second.sliced(4)}));
        QVERIFY(!frames.isBroken());
    }

    static void framesOfABadLengthEndIt() {
        for (const quint32 length :
             {quint32{0}, static_cast<quint32>(kMostBrowserBytes) + 1, quint32{0xFFFFFFFF}}) {
            QByteArray head(4, '\0');
            std::memcpy(head.data(), &length, sizeof(length));
            BrowserFrames frames;
            frames.add(head);
            QVERIFY(!frames.next());
            QVERIFY(frames.isBroken());
            frames.add(BrowserFrames::framed({{u"a"_s, 1}}));
            QVERIFY(!frames.next());
        }
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void readsMessages() {
        const auto hello = parseBrowserMessage(json({{u"type"_s, u"hello"_s},
                                                     {u"protocol"_s, 1},
                                                     {u"browser"_s, u"firefox"_s},
                                                     {u"version"_s, u"0.1.0"_s}}));
        QVERIFY(hello && hello->type == Type::Hello);
        QCOMPARE(hello->browser, u"firefox"_s);
        const auto list = parseBrowserMessage(json(tabs(tab())));
        QVERIFY(list && list->type == Type::Tabs);
        QCOMPARE(list->request, 3);
        QCOMPARE(list->tabs, (QList<BrowserTab>{{.id = 7,
                                                 .window = 2,
                                                 .title = u"A title"_s,
                                                 .url = u"https://example.org/"_s,
                                                 .front = true,
                                                 .used = 1'766'400'000'000}}));
        const auto text = parseBrowserMessage(json(page()));
        QVERIFY(text && text->type == Type::Page);
        QCOMPARE(text->page.text, u"Words"_s);
        QVERIFY(text->page.selection);
        const auto done = parseBrowserMessage(
            json({{u"type"_s, u"done"_s}, {u"request"_s, 4}, {u"problem"_s, u"permission"_s}}));
        QVERIFY(done && done->type == Type::Done && done->problem == u"permission");
        const auto pause =
            parseBrowserMessage(json({{u"type"_s, u"pause"_s}, {u"site"_s, u"m.youtube.com"_s}}));
        QVERIFY(pause && pause->site == u"m.youtube.com");
    }

    static void refusesWhatIsNotRight() {
        const QJsonObject done{
            {u"type"_s, u"done"_s}, {u"request"_s, 4}, {u"problem"_s, QString()}};
        QVERIFY(parseBrowserMessage(json(done)));
        const QList<QByteArray> bad{
            "",
            "[]",
            "{",
            json({{u"type"_s, u"run"_s}, {u"command"_s, u"ls"_s}}),
            json(with(done, u"request"_s, 0)),
            json(with(done, u"request"_s, 1.5)),
            json(with(done, u"request"_s, u"4"_s)),
            json(with(done, u"problem"_s, u"else"_s)),
            json(without(done, u"problem"_s)),
            json(tabs(with(tab(), u"id"_s, -1))),
            json(tabs(with(tab(), u"id"_s, 1e12))),
            json(tabs(with(tab(), u"front"_s, 1))),
            json(tabs(without(tab(), u"title"_s))),
            json(tabs(with(tab(), u"url"_s, QString(2001, u'x')))),
            json(with(tabs(tab()), u"tabs"_s, u"none"_s)),
            json(without(page(), u"selection"_s)),
            json(with(page(), u"text"_s, QString(kMostAttachedText + 1, u'x'))),
            json({{u"type"_s, u"pause"_s}, {u"site"_s, u"not a site"_s}}),
            json({{u"type"_s, u"pause"_s}, {u"site"_s, u"a.com\nb.com"_s}}),
        };
        for (const QByteArray& message : bad) {
            QVERIFY2(!parseBrowserMessage(message), message.left(80).constData());
        }
        QJsonArray many;
        for (qsizetype i = 0; i <= kMostBrowserTabs; ++i) {
            many.append(tab());
        }
        QVERIFY(!parseBrowserMessage(json(with(tabs(tab()), u"tabs"_s, many))));
    }

    static void readsSites() {
        QCOMPARE(websitesIn(u" YouTube.com \nhttps://www.reddit.com/r/all\n\nyoutube.com\n"
                            "münchen.example\nword\nhalf a line\nlocalhost\n.com\na_b.com"_s),
                 (QStringList{u"youtube.com"_s, u"reddit.com"_s, u"xn--mnchen-3ya.example"_s,
                              u"localhost"_s}));
    }

    static void findsSitesInAddresses() {
        const QStringList sites = websitesIn(u"bank.example\nmünchen.example"_s);
        QVERIFY(isOnSite(u"https://bank.example/account?id=1"_s, sites));
        QVERIFY(isOnSite(u"https://www.Bank.example:8443/"_s, sites));
        QVERIFY(isOnSite(u"https://bank.example./"_s, sites));
        QVERIFY(isOnSite(u"https://münchen.example/"_s, sites));
        QVERIFY(!isOnSite(u"https://notbank.example/"_s, sites));
        QVERIFY(!isOnSite(u"https://example.org/?to=bank.example"_s, sites));
        QVERIFY(!isOnSite(QString(), sites));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void tellsWhichSitesRest() {
        const QStringList sites{u"youtube.com"_s, u"reddit.com"_s};
        const QJsonObject block = focusMessage(u"block"_s, sites, {}, u"Write"_s, 3);
        QCOMPARE(block.value(u"mode"_s).toString(), u"block"_s);
        QCOMPARE(sitesOf(block), sites);
        QCOMPARE(block.value(u"pause"_s).toInt(), 3);
        // A pause frees the line that stands for the site.
        QCOMPARE(sitesOf(focusMessage(u"block"_s, sites, {u"m.youtube.com"_s}, {}, 3)),
                 QStringList{u"reddit.com"_s});
        QCOMPARE(sitesOf(focusMessage(u"block"_s, sites, {u"notyoutube.com"_s}, {}, 3)), sites);
        QCOMPARE(
            focusMessage(u"block"_s, {u"a.com"_s}, {u"a.com"_s}, {}, 3).value(u"mode"_s).toString(),
            u"off"_s);
        QCOMPARE(sitesOf(focusMessage(u"allow"_s, {u"a.com"_s}, {u"b.com"_s}, {}, 3)),
                 (QStringList{u"a.com"_s, u"b.com"_s}));
        // Nothing is allowed: it is not set up yet, so nothing is blocked either.
        QCOMPARE(focusMessage(u"allow"_s, {}, {u"b.com"_s}, {}, 3).value(u"mode"_s).toString(),
                 u"off"_s);
        QCOMPARE(focusMessage(u"off"_s, sites, {}, {}, 3).value(u"mode"_s).toString(), u"off"_s);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void knowsTheBrowsersFolders() {
        const QList<BrowserPlace> places = browserPlaces(u"/home/a"_s, u"/home/a/.config"_s);
        QHash<QString, QString> manifests;
        for (const BrowserPlace& place : places) {
            manifests.insert(place.id, place.manifest());
        }
        const QString end = u"/NativeMessagingHosts/io.daylayer.browser.json"_s;
        QCOMPARE(manifests.size(), 6);
        QCOMPARE(manifests.value(u"chrome"_s), u"/home/a/.config/google-chrome"_s + end);
        QCOMPARE(manifests.value(u"chromium"_s), u"/home/a/.config/chromium"_s + end);
        QCOMPARE(manifests.value(u"edge"_s), u"/home/a/.config/microsoft-edge"_s + end);
        QCOMPARE(manifests.value(u"brave"_s),
                 u"/home/a/.config/BraveSoftware/Brave-Browser"_s + end);
        QCOMPARE(manifests.value(u"vivaldi"_s), u"/home/a/.config/vivaldi"_s + end);
        QCOMPARE(manifests.value(u"firefox"_s),
                 u"/home/a/.mozilla/native-messaging-hosts/io.daylayer.browser.json"_s);
    }

    static void allowsOnlyItsOwnExtension() {
        const QByteArray chromium = hostManifest(false, u"/opt/a \"b\"/daylayer"_s);
        QCOMPARE(hostProgram(chromium), u"/opt/a \"b\"/daylayer"_s);
        const QJsonObject object = QJsonDocument::fromJson(chromium).object();
        const QString origin = u"chrome-extension://"_s + kChromiumExtension + u'/';
        QCOMPARE(object.value(u"allowed_origins"_s).toArray(), QJsonArray{origin});
        QVERIFY(!object.contains(u"allowed_extensions"_s));
        QCOMPARE(QJsonDocument::fromJson(hostManifest(true, u"/d"_s))
                     .object()
                     .value(u"allowed_extensions"_s)
                     .toArray(),
                 QJsonArray{QString(kFirefoxExtension)});
        const QString file = u"/home/a/.mozilla/native-messaging-hosts/io.daylayer.browser.json"_s;
        QCOMPARE(browserCall({origin}), BrowserCall::Ours);
        QCOMPARE(browserCall({u"chrome-extension://aaaa/"_s}), BrowserCall::Refused);
        QCOMPARE(browserCall({file, kFirefoxExtension}), BrowserCall::Ours);
        QCOMPARE(browserCall({file, u"other@example.org"_s}), BrowserCall::Refused);
        QCOMPARE(browserCall({u"toggle"_s}), BrowserCall::None);
        QCOMPARE(browserCall({}), BrowserCall::None);
    }

    // The key in the manifest gives the id that the host manifest allows.
    static void theKeyFitsTheId() {
        QFile file(QStringLiteral(DAYLAYER_BROWSER_EXTENSION) + u"/manifest.json"_s);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray key = QByteArray::fromBase64(
            QJsonDocument::fromJson(file.readAll()).object().value(u"key"_s).toString().toLatin1());
        const QByteArray hash =
            QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex().left(32);
        QString id;
        for (const char digit : hash) {
            id += QChar(u'a' + QByteArray(1, digit).toInt(nullptr, 16));
        }
        QCOMPARE(id, QString(kChromiumExtension));
    }
};

QTEST_APPLESS_MAIN(TestBrowser)
#include "test_browser.moc"
