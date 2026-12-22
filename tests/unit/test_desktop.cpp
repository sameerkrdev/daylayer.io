// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/desktop/desktop_settings.h"
#include "core/desktop/games.h"
#include "core/desktop/idle_apps.h"
#include "core/desktop/proxy.h"
#include "core/desktop/streams.h"
#include "core/desktop/year_store.h"
#include "core/system/diagnostics.h"
#include "core/system/saved_pictures.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kMinute = 60'000;

const char* const kDump = R"([
 {"id": 40, "type": "PipeWire:Interface:Client",
  "info": {"props": {"application.name": "Player", "pipewire.sec.pid": 501}}},
 {"id": 41, "type": "PipeWire:Interface:Client",
  "info": {"props": {"application.name": "Box", "pipewire.access.portal.app_id": "org.box.Box"}}},
 {"id": 50, "type": "PipeWire:Interface:Node",
  "info": {"state": "running",
           "props": {"media.class": "Stream/Output/Audio", "client.id": 40, "media.name": "Song"},
           "params": {"Props": [{"channelVolumes": [0.125, 0.125], "mute": true}]}}},
 {"id": 51, "type": "PipeWire:Interface:Node",
  "info": {"state": "running", "props": {"media.class": "Stream/Input/Audio", "client.id": 41}}},
 {"id": 52, "type": "PipeWire:Interface:Node",
  "info": {"state": "running", "props": {"media.class": "Stream/Output/Audio/Internal"}}},
 {"id": 53, "type": "PipeWire:Interface:Node",
  "info": {"state": "idle", "props": {"media.class": "Stream/Output/Audio", "node.name": "quiet"}}},
 {"id": 54, "type": "PipeWire:Interface:Node",
  "info": {"state": "running", "props": {"media.class": "Audio/Sink"}}},
 {"id": 55, "type": "PipeWire:Interface:Node",
  "info": {"props": {"media.class": "Audio/Source", "node.name": "alsa_input.headset"}}}
])";

QList<qint64> parents(qint64 process) {
    return process == 501 ? QList<qint64>{501, 500, 1} : QList<qint64>{process, 1};
}

} // namespace

class TestDesktop : public QObject {
    Q_OBJECT

private slots:
    static void streamsAreRead() {
        const QList<Stream> streams = streamsOf(kDump);
        QCOMPARE(streams.size(), 3);
        QCOMPARE(streams.at(0).app, u"Player"_s);
        QCOMPARE(streams.at(0).title, u"Song"_s);
        QCOMPARE(streams.at(0).volume, 50);
        QVERIFY(streams.at(0).muted && streams.at(0).playing && streams.at(0).running);
        QVERIFY(!streams.at(1).playing);
        QCOMPARE(streams.at(2).app, u"quiet"_s);
        QVERIFY(streamsOf("nonsense").isEmpty());
        QCOMPARE(soundSources(kDump), QStringList{u"alsa_input.headset"_s});
    }

    static void whoPlaysOrRecords() {
        const QList<Stream> streams = streamsOf(kDump);
        const BusyApps both = busyApps(
            streams, parents, {{500, u"player.desktop"_s}, {700, u"org.box.Box.desktop"_s}});
        QCOMPARE(both.apps, (QStringList{u"player.desktop"_s, u"org.box.Box.desktop"_s}));
        QVERIFY(!both.unknown);
        // The recording app is not among the windows: nobody may be quit.
        QVERIFY(busyApps(streams, parents, {{500, u"player.desktop"_s}}).unknown);
        QVERIFY(!busyApps({}, parents, {}).unknown);
    }

    static void idleApps() {
        IdleApps idle;
        const QHash<QString, int> rules{{u"a"_s, 3}, {u"b"_s, 5}};
        const QStringList running{u"a"_s, u"b"_s, u"c"_s};
        idle.front(u"a"_s, 0);
        QVERIFY(idle.due(rules, running, 0).isEmpty());
        QVERIFY(idle.due(rules, running, 4 * kMinute).isEmpty()); // a is in front.
        idle.front(u"c"_s, 4 * kMinute);
        QCOMPARE(idle.due(rules, running, 6 * kMinute), QStringList{u"b"_s});
        QCOMPARE(idle.due(rules, running, 7 * kMinute), (QStringList{u"a"_s, u"b"_s}));
        idle.asked(u"a"_s);
        idle.asked(u"b"_s);
        QVERIFY(idle.due(rules, running, 60 * kMinute).isEmpty()); // They may be asking.
        idle.front(u"a"_s, 60 * kMinute);
        idle.front(u"c"_s, 61 * kMinute);
        QCOMPARE(idle.due(rules, running, 64 * kMinute), QStringList{u"a"_s});
        // It was closed and opened again: the time starts anew.
        QVERIFY(idle.due(rules, {u"c"_s}, 65 * kMinute).isEmpty());
        QVERIFY(idle.due(rules, running, 66 * kMinute).isEmpty());
    }

    static void quitRulesAndTitles() {
        const auto rules =
            quitRules(u"Slack\n org.gnome.Maps.desktop = 10 min\n\n= 4\nX = no"_s, 3);
        QCOMPARE(rules, (QHash<QString, int>{
                            {u"slack"_s, 3}, {u"org.gnome.maps.desktop"_s, 10}, {u"x"_s, 3}}));
        QVERIFY(looksUnsaved(u"*notes.txt"_s) && looksUnsaved(u"● main.cpp"_s));
        QVERIFY(!looksUnsaved(u"notes.txt"_s));
    }

    static void keyboardOptions() {
        QVERIFY(textList(u"@as []"_s).isEmpty());
        QCOMPARE(textList(u"['a', 'it\\'s']"_s), (QStringList{u"a"_s, u"it's"_s}));
        QCOMPARE(textList(writtenList({u"it's"_s, u"b\\"_s})), (QStringList{u"it's"_s, u"b\\"_s}));
        const QStringList before{u"compose:ralt"_s, u"caps:escape"_s};
        const QStringList with = withHyper(before);
        QCOMPARE(with, (QStringList{u"compose:ralt"_s, u"caps:hyper"_s}));
        QVERIFY(hasHyper(with) && !hasHyper(before));
        QCOMPARE(withoutHyper(with, before), before);
        QCOMPARE(withoutHyper({u"caps:hyper"_s, u"caps:none"_s}, before),
                 QStringList{u"caps:none"_s});
    }

    static void darkHours() {
        const QTime evening(20, 0);
        const QTime morning(7, 0);
        QVERIFY(isDark({23, 0}, evening, morning) && isDark({6, 59}, evening, morning));
        QVERIFY(!isDark({7, 0}, evening, morning) && !isDark({12, 0}, evening, morning));
        QVERIFY(isDark({10, 0}, {9, 0}, {17, 0}) && !isDark({17, 0}, {9, 0}, {17, 0}));
        const QDate day(2026, 12, 22);
        QCOMPARE(nextChange({day, {12, 0}}, evening, morning), QDateTime(day, evening));
        QCOMPARE(nextChange({day, {20, 0}}, evening, morning), QDateTime(day.addDays(1), morning));
    }

    static void steamGames() {
        const SteamGame game =
            steamGame(u"\"AppState\"\n{\n\t\"appid\"\t\t\"400\"\n\t\"name\"\t\t\"Portal\"\n}"_s);
        QCOMPARE(game.id, u"400"_s);
        QCOMPARE(game.name, u"Portal"_s);
        QVERIFY(steamGame(u"\"appid\" \"1\" \"name\" \"Proton 9.0\""_s).id.isEmpty());
        QVERIFY(steamGame(u"\"appid\" \"1; x\" \"name\" \"Y\""_s).id.isEmpty());
    }

    static void yearCounts() {
        const QTemporaryDir folder;
        const QString path = folder.filePath(u"sub/year.json"_s);
        const YearStore store(path);
        const QDate day(2026, 12, 22);
        QCOMPARE(store.year(2026).opened, 0);
        store.opened(day);
        store.opened(day);
        store.opened(day.addDays(1));
        store.opened(day.addYears(1)); // Not in this year.
        QCOMPARE(store.year(2026).opened, 3);
        QCOMPARE(store.year(2026).days, 2);
        QCOMPARE(QFile::permissions(path) & (QFile::ReadGroup | QFile::ReadOther),
                 QFile::Permissions());
        QVERIFY(store.clear());
        QCOMPARE(store.year(2026).opened, 0);
        QVERIFY(store.clear()); // Nothing is there any more.
    }

    static void yearUses() {
        const QTemporaryDir folder;
        const YearStore store(folder.filePath(u"year.json"_s));
        const QDate day(2026, 12, 22);
        store.used(u"app:a"_s, u"A"_s, day);
        store.used(u"app:b"_s, u"B"_s, day);
        store.used(u"app:b"_s, u"B"_s, day);
        store.focused(25, day);
        const YearStore::Year year = store.year(2026);
        QCOMPARE(year.focusMinutes, 25);
        QCOMPARE(year.used.size(), 2);
        QCOMPARE(year.used.constFirst().title, u"B"_s);
    }

    static void readsProxies() {
        QCOMPARE(proxyAddress(u" proxy.example:8080 "_s),
                 (ProxyAddress{.host = u"proxy.example"_s, .port = 8080}));
        QCOMPARE(proxyAddress(u"socks5://127.0.0.1:1080"_s),
                 (ProxyAddress{.socks = true, .host = u"127.0.0.1"_s, .port = 1080}));
        for (const QString& wrong : {u"http://"_s, u"system"_s, u"none"_s, u"http://a"_s,
                                     u"http://me:secret@a:80"_s, u"ftp://a:21"_s, QString()}) {
            QVERIFY(!proxyAddress(wrong).has_value());
        }
    }

    static void readsGames() {
        QCOMPARE(lutrisGames(R"([{"id":12,"name":"Osmos"},{"id":0,"name":"x"},{"id":3}])"),
                 (QList<Game>{{.name = u"Osmos"_s, .link = u"lutris:rungameid/12"_s}}));
        QCOMPARE(
            heroicGames(u"legendary"_s, R"({"Sugar":{"title":"A Game"},"Salt":{}})", {}),
            (QList<Game>{{.name = u"A Game"_s, .link = u"heroic://launch/legendary/Sugar"_s}}));
        QCOMPARE(heroicGames(u"gog"_s, R"({"installed":[{"appName":"7"},{"appName":"8"}]})",
                             R"({"games":[{"app_name":"7","title":"Seven"}]})"),
                 (QList<Game>{{.name = u"Seven"_s, .link = u"heroic://launch/gog/7"_s}}));
        QCOMPARE(heroicGames(u"sideload"_s, {},
                             R"({"games":[{"app_name":"a/b","title":"Own","is_installed":true},
                                          {"app_name":"c","title":"Gone"}]})"),
                 (QList<Game>{{.name = u"Own"_s, .link = u"heroic://launch/sideload/a%2Fb"_s}}));
        QCOMPARE(bottlesGames("abc:\n  bottle:\n    name: My Bottle\n    path: My-Bottle\n"
                              "  icon: ''\n  id: 1\n  name: 'Tom''s game'\n"
                              "def:\n  name: No bottle\n"),
                 (QList<Game>{{.name = u"Tom's game"_s,
                               .link = u"bottles:run/My%20Bottle/Tom%27s%20game"_s}}));
        QVERIFY(lutrisGames("no").isEmpty() && bottlesGames("- a\n").isEmpty());
    }

    static void diagnosticsHideTheUser() {
        const QString text = diagnosticsText(
            {{.section = u"System"_s, .name = u"Folder"_s, .value = u"/home/ann/x\ny on ANN"_s},
             {.section = u"System"_s, .name = u"Desktop"_s, .value = u"Annotated"_s}},
            {u"/home/ann"_s, u"ann"_s, QString()});
        QVERIFY(text.contains(u"System"_s) && text.contains(u"Annotated"_s));
        QVERIFY(!text.contains(u"/home/ann"_s) && !text.contains(u"ANN"_s));
        QCOMPARE(systemName(u"ID=x\nPRETTY_NAME=\"Ubuntu 26.04 LTS\"\n"_s), u"Ubuntu 26.04 LTS"_s);
        QVERIFY(systemName(u"ID=x"_s).isEmpty());
    }

    static void tidiesOnlyItsOwnPictures() {
        constexpr qint64 kDay = kMinute * 60 * 24;
        constexpr qint64 kNow = 100 * kDay;
        const SavedPicture old{.path = u"/a/b.png"_s, .size = 10, .modified = kNow - (31 * kDay)};
        const PictureNow same{.size = 10, .modified = old.modified, .plainFile = true};
        QCOMPARE(savedPicturesFromJson(savedPicturesToJson({old})), QList<SavedPicture>{old});
        QVERIFY(savedPicturesFromJson("no").isEmpty());
        QCOMPARE(tidyPicture(old, same, kNow, 30), Tidy::Trash);
        QCOMPARE(tidyPicture(old, same, kNow, 90), Tidy::Leave);
        QCOMPARE(tidyPicture(old, same, kNow, 0), Tidy::Leave);
        SavedPicture kept = old;
        kept.kept = true;
        QCOMPARE(tidyPicture(kept, same, kNow, 30), Tidy::Leave);
        PictureNow changed = same;
        changed.size = 11;
        QCOMPARE(tidyPicture(old, changed, kNow, 30), Tidy::Forget);
        PictureNow link = same;
        link.plainFile = false;
        QCOMPARE(tidyPicture(old, link, kNow, 30), Tidy::Forget);
        QCOMPARE(tidyPicture(old, std::nullopt, kNow, 30), Tidy::Forget);
    }
};

QTEST_APPLESS_MAIN(TestDesktop)
#include "test_desktop.moc"
