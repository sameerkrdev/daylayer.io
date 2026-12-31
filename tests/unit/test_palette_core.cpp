// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/card_row.h"
#include "core/palette/desktop_entry.h"
#include "core/palette/fuzzy.h"
#include "core/palette/palette_store.h"
#include "core/palette/script_file.h"
#include "core/palette/suggest_keys.h"
#include "core/palette/trigger.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

using namespace daylayer::core;

class TestPaletteCore : public QObject {
    Q_OBJECT

private slots:
    void findsFeaturesByName() {
        const QString name = "Emoji, timers and snippets";
        QVERIFY(startsWords("emoji", name));
        QVERIFY(startsWords("Snip tim", name));
        QVERIFY(!startsWords("and", name));
        QVERIFY(!startsWords("em", name));
        QVERIFY(!startsWords("emoji keyboard", name));
        QVERIFY(!startsWords("moji", name));
    }

    void putsADamagedFileAside() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("palette.json");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{\"snippets\": [");
        file.close();
        PaletteStore store(path);
        store.addSnippet({.name = "new", .value = "text"});
        const QStringList aside = QDir(dir.path()).entryList({"palette.json.damaged-*"});
        QCOMPARE(aside.size(), 1);
        QFile kept(dir.filePath(aside.first()));
        QVERIFY(kept.open(QIODevice::ReadOnly));
        QCOMPARE(kept.readAll(), "{\"snippets\": [");
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only comparisons.
    void ranksMatches() {
        const auto score = [](const char* query, const char* text) {
            return matchScore(query, text, Match::Fuzzy);
        };
        QVERIFY(score("files", "Files") > score("fi", "Files"));
        QVERIFY(score("fi", "Files") > score("fi", "My files"));
        QVERIFY(score("code", "Visual Studio Code") > score("ode", "Visual Studio Code"));
        QVERIFY(score("vsc", "Visual Studio Code") > score("vsc", "Vertical scale"));
        QVERIFY(score("frfx", "Firefox") > 0);
        QVERIFY(score("off", "LibreOffice") > score("ffi", "LibreOffice"));
        QVERIFY(score("studio code", "Visual Studio Code") > 0);
        QCOMPARE(score("xyz", "Firefox"), 0);
        QCOMPARE(score("fire xyz", "Firefox"), 0);
        QCOMPARE(score(" ", "Firefox"), 0);
        QCOMPARE(matchScore("frfx", "Firefox", Match::Strict), 0);
        QCOMPARE(score("rfx", "Firefox"), 0);
        QVERIFY(matchScore("rfx", "Firefox", Match::Loose) > 0);
        QVERIFY(matchScore("frfx", "Firefox", Match::Loose) >
                matchScore("rfx", "Firefox", Match::Loose));
        QCOMPARE(matchScore("xyz", "Firefox", Match::Loose), 0);
    }

    void suggestsFreeKeys() {
        QCOMPARE(suggestKeys("Clipboard history", {}), QString("Ctrl+Alt+C"));
        QCOMPARE(suggestKeys("Clipboard history", {"Ctrl+Alt+C"}), QString("Ctrl+Alt+H"));
        QCOMPARE(suggestKeys("Clip", {"Ctrl+Alt+C"}), QString("Ctrl+Alt+L"));
        QCOMPARE(suggestKeys("T", {}), QString()); // GNOME's terminal.
        QCOMPARE(suggestKeys("\u0964 12", {}), QString());
    }

    void readsScriptHeads() {
        const QString head = "#!/bin/sh\n# @raycast.title  Deploy it \n// @daylayer.mode silent\n";
        QCOMPARE(scriptField(head, "title"), QString("Deploy it"));
        QCOMPARE(scriptField(head, "mode"), QString("silent"));
        QCOMPARE(scriptField(head, "icon"), QString());
        const ScriptArgument plain = scriptArgument(R"({"type": "text", "placeholder": "Name"})");
        QCOMPARE(plain.prompt, QString("Name"));
        QVERIFY(plain.choices.isEmpty());
        const ScriptArgument list = scriptArgument(
            R"({"type": "dropdown", "data": [{"title": "Test", "value": "t"}, {"value": "p"}, {}]})");
        QCOMPARE(list.choices.size(), 2);
        QCOMPARE(list.choices.at(0).second, QString("t"));
        QCOMPARE(list.choices.at(1).first, QString("p"));
    }

    void resolvesScriptPaths() {
        QCOMPARE(scriptPath("~/work", "/s", "/home/a"), QString("/home/a/work"));
        QCOMPARE(scriptPath("~", "/s", "/home/a"), QString("/home/a"));
        QCOMPARE(scriptPath("icons/a.png", "/s", "/home/a"), QString("/s/icons/a.png"));
        QCOMPARE(scriptPath("..", "/s/t", "/home/a"), QString("/s"));
        QCOMPARE(scriptPath("/srv", "/s", "/home/a"), QString("/srv"));
        QCOMPARE(scriptPath("https://example.org/a.png", "/s", "/home/a"), QString());
        QCOMPARE(scriptPath("", "/s", "/home/a"), QString());
    }

    void writesScriptsToStartFrom() {
        QCOMPARE(scriptFileName("Say hello!", ScriptLanguage::Shell), QString("say-hello.sh"));
        QCOMPARE(scriptFileName("../..", ScriptLanguage::Python), QString("script.py"));
        const QString text =
            QString::fromUtf8(scriptTemplate("Say\nrm -rf", ScriptLanguage::Shell));
        QVERIFY(text.startsWith("#!/bin/sh\n"));
        QCOMPARE(scriptField(text, "title"), QString("Say rm -rf"));
        QCOMPARE(scriptField(text, "mode"), QString("fullOutput"));
        QCOMPARE(scriptField(text, "argument1"), QString()); // Only an example yet.
    }

    void readyAliasesGiveWay() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("palette.json");
        const QHash<QString, QString> ready{{"clips", "cb"}, {"shot", "ss"}};
        PaletteStore store(path);
        store.setReadyAliases(ready);
        QCOMPARE(store.alias("clips"), QString("cb"));
        QVERIFY(!store.hasOwnAlias("clips"));
        store.setAlias("other", "CB"); // Taken by another command, until that lets go.
        QCOMPARE(store.alias("clips"), QString());
        store.setAlias("other", "");
        QCOMPARE(store.alias("clips"), QString("cb"));
        store.setAlias("clips", ""); // Taken away, for good.
        store.setAlias("shot", "");
        PaletteStore again(path);
        again.setReadyAliases(ready);
        QCOMPARE(again.alias("clips"), QString());
        QCOMPARE(again.alias("shot"), QString());
        again.setAlias("clips", "v");
        QCOMPARE(again.alias("clips"), QString("v"));
    }

    void movesFavoritesAndRestores() {
        const QTemporaryDir dir;
        PaletteStore store(dir.filePath("palette.json"));
        for (const char* id : {"a", "b", "c"}) {
            store.setFavorite(id, true);
        }
        store.moveFavorite("c", "a");
        QCOMPARE(store.favorites(), QStringList({"c", "a", "b"}));
        store.moveFavorite("c", "missing");
        QCOMPARE(store.favorites(), QStringList({"c", "a", "b"}));
        store.setAlias("a", "x");
        store.setFallback("script:a.sh", true);
        const QJsonObject before = store.data();
        store.setAlias("b", "y");
        store.setFallback("script:a.sh", false);
        store.restore(before);
        QCOMPARE(store.data(), before);
        QCOMPARE(store.alias("b"), QString());
        QCOMPARE(PaletteStore(dir.filePath("palette.json")).fallbacks(),
                 QStringList{"script:a.sh"});
    }

    void readsDesktopEntries() {
        const QByteArray contents = "# comment\n"
                                    "[Desktop Entry]\n"
                                    "Type=Application\n"
                                    "Name=Files\n"
                                    "Name[de]=Dateien\n"
                                    "Keywords=folder;manager;\n"
                                    "Exec=nautilus --new-window %U\n"
                                    "Icon=org.gnome.Nautilus\n"
                                    "OnlyShowIn=GNOME;\n"
                                    "Actions=new;missing;\n"
                                    "[Desktop Action new]\n"
                                    "Name=New Window\n"
                                    "Exec=nautilus --new-window\n";
        const auto parsed = parseDesktopEntry("/a.desktop", contents, {"de_AT", "de"}, {"GNOME"});
        QVERIFY(parsed.has_value());
        const DesktopEntry entry = parsed.value_or(DesktopEntry{});
        QCOMPARE(entry.name, QString("Dateien"));
        QCOMPARE(entry.keywords, QStringList({"folder", "manager"}));
        QCOMPARE(entry.actions.size(), 1);
        QCOMPARE(execArguments(entry, entry.exec), QStringList({"nautilus", "--new-window"}));
        QVERIFY(!parseDesktopEntry("/a.desktop", contents, {}, {"KDE"}));
        QVERIFY(!parseDesktopEntry("/a.desktop", "[Desktop Entry]\nType=Link\nName=x\nExec=x\n", {},
                                   {}));
        QVERIFY(!parseDesktopEntry(
            "/a.desktop", "[Desktop Entry]\nType=Application\nName=x\nExec=x\nHidden=true\n", {},
            {}));
    }

    void splitsExecLines() {
        DesktopEntry entry;
        entry.name = "My App";
        entry.icon = "my-icon";
        QCOMPARE(execArguments(entry, "app \"two words\" --x=%f %i %c 100%%"),
                 QStringList({"app", "two words", "--x=", "--icon", "my-icon", "My App", "100%"}));
        QCOMPARE(execArguments(entry, "sh -c \"echo \\\"hi\\\" ; rm x\""),
                 QStringList({"sh", "-c", "echo \"hi\" ; rm x"}));
        QCOMPARE(execArguments(entry, "app \"open"), QStringList());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only comparisons.
    void remembersUse() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("deep/palette.json");
        const QDateTime now(QDate(2026, 12, 11), QTime(10, 0));
        {
            PaletteStore store(path);
            store.recordUse("a", now.addDays(-60));
            store.recordUse("b", now.addSecs(-60));
            store.recordUse("b", now);
            store.setFavorite("a", true);
            store.setHidden("a", true);
            store.setHidden("b", true);
            store.setHidden("b", false);
            store.setAlias("a", "xx");
            store.setAlias("b", "XX"); // Taken over.
            store.addLink({.name = "gh", .value = "https://github.com/search?q={query}"});
            store.addSnippet({.name = "mail", .value = "Hello"});
            store.addSnippet({.name = "mail", .value = "Hi"});
            store.addSite({.name = "ex", .value = "https://example.com/?q={query}"});
            store.addTodo({.name = "milk", .value = {}});
            store.setShortcut({.id = "a", .title = "A", .keys = "Ctrl+Alt+E"});
            store.setShortcut({.id = "b", .title = "B", .keys = "Ctrl+Alt+E"}); // Taken over.
            store.setShortcut({.id = "c", .title = "C", .keys = "F5"});
            store.setShortcut({.id = "c", .title = "C", .keys = {}}); // Removed.
        }
        const PaletteStore store(path);
        QVERIFY(store.useScore("b", now) > store.useScore("a", now));
        QCOMPARE(store.useScore("c", now), 0);
        QCOMPARE(store.recent(), QStringList({"b", "a"}));
        QCOMPARE(store.favorites(), QStringList({"a"}));
        QVERIFY(store.isHidden("a"));
        QVERIFY(!store.isHidden("b"));
        QCOMPARE(store.alias("a"), QString());
        QCOMPARE(store.alias("b"), QString("XX"));
        QCOMPARE(store.links().size(), 1);
        QCOMPARE(store.snippets().size(), 1);
        QCOMPARE(store.snippets().constFirst().value, QString("Hi"));
        QCOMPARE(store.sites().size(), 1);
        QCOMPARE(store.todos().size(), 1);
        QCOMPARE(store.shortcuts().size(), 1);
        QCOMPARE(store.keysOf("a"), QString());
        QCOMPARE(store.keysOf("b"), QString("Ctrl+Alt+E"));
        QCOMPARE(QFile::permissions(path) & (QFile::ReadGroup | QFile::ReadOther),
                 QFile::Permissions());
    }

    void writesPortalTriggers() {
        QCOMPARE(portalTrigger("Ctrl+Alt+E"), QString("CTRL+ALT+e"));
        QCOMPARE(portalTrigger("Meta+Shift+Space"), QString("LOGO+SHIFT+space"));
        QCOMPARE(portalTrigger("Ctrl++"), QString("CTRL+plus"));
        QCOMPARE(portalTrigger("F5"), QString("F5"));
        QCOMPARE(portalTrigger("Ctrl+PgDown"), QString("CTRL+Page_Down"));
    }

    void writesGnomeAccelerators() {
        QCOMPARE(gnomeAccelerator("Ctrl+Alt+E"), QString("<Control><Alt>e"));
        QCOMPARE(gnomeAccelerator("Meta+Shift+Space"), QString("<Super><Shift>space"));
        QCOMPARE(gnomeAccelerator("Ctrl++"), QString("<Control>plus"));
        QCOMPARE(gnomeAccelerator("F5"), QString("F5"));
        QCOMPARE(gnomeAccelerator("Hyper+E"), QString("<Hyper>e"));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void readsPairsOfKeys() {
        QCOMPARE(keySteps("Ctrl+Alt+E").first, QString("Ctrl+Alt+E")); // As saved before pairs.
        QVERIFY(keySteps("Ctrl+Alt+E").second.isEmpty());
        QCOMPARE(keySteps("Meta+W, T").first, QString("Meta+W"));
        QCOMPARE(keySteps("Meta+W, T").second, QString("T"));
        QCOMPARE(keySteps("Meta+W, Ctrl+Left").second, QString("Ctrl+Left"));
        QCOMPARE(keySteps("Ctrl+,").first, QString("Ctrl+,"));
        QVERIFY(keySteps("Ctrl+,").second.isEmpty());
        QCOMPARE(keySteps("Ctrl+,, ,").first, QString("Ctrl+,"));
        QCOMPARE(keySteps("Ctrl+,, ,").second, QString(","));
        QCOMPARE(gnomeAccelerator(keySteps("Meta+W, Shift+Left").second), QString("<Shift>Left"));
        QCOMPARE(gnomeAccelerator("Media Next"), QString("XF86AudioNext"));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void knowsKeysThatAreForTyping() {
        for (const char* key :
             {"T", "1", "Space", "Return", "Tab", "Esc", "Left", "Shift+T", "?"}) {
            QVERIFY2(!standsAlone(key), key);
        }
        for (const char* key : {"F5", "Shift+F5", "Print", "Media Play", "Ctrl+T", "Hyper+E"}) {
            QVERIFY2(standsAlone(key), key);
        }
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void findsClashingKeys() {
        QCOMPARE(keyClash("Meta+W", "Meta+W"), KeyClash::Same);
        QCOMPARE(keyClash("Meta+W", "Meta+W, T"), KeyClash::StartsOther);
        QCOMPARE(keyClash("Meta+W, T", "Meta+W"), KeyClash::OtherStarts);
        QCOMPARE(keyClash("Meta+W, T", "Meta+W, L"), KeyClash::None);
        QCOMPARE(keyClash("Meta+W, T", "T"), KeyClash::None);
        QCOMPARE(keyClash("", ""), KeyClash::None);
        const auto gnome = gnomeKeys("org.gnome.desktop.wm.keybindings move-to-workspace-left "
                                     "['<Super><Shift>Page_Up', '<Primary>Left']\n"
                                     "org.gnome.desktop.wm.keybindings raise @as []\n"
                                     "org.gnome.mutter.keybindings x ['']\n");
        QCOMPARE(gnome.size(), 2);
        QCOMPARE(gnome.value(comparable("<Shift><Super>Page_Up")),
                 QString("move to workspace left"));
        QCOMPARE(gnome.value(comparable(gnomeAccelerator("Ctrl+Left"))),
                 QString("move to workspace left"));
        // One that the user made.
        const auto own = gnomeKeys("org.gnome.x.custom-keybinding:/a/ binding '<Super>t'\n"
                                   "org.gnome.x.custom-keybinding:/a/ command 'kgx'\n"
                                   "org.gnome.x.custom-keybinding:/a/ name 'My terminal'\n");
        QCOMPARE(own.size(), 1);
        QCOMPARE(own.value(comparable("<Super>t")), QString("My terminal"));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void readsKeysFromGnome() {
        for (const char* keys : {"Ctrl+Alt+E", "Meta+Shift+Space", "Ctrl+PgUp", "Print", "Ctrl+,",
                                 "Hyper+E", "Meta+Ctrl+Alt+Shift+F5", "Ctrl+Tab", "Alt+Return"}) {
            QCOMPARE(keysOfAccelerator(gnomeAccelerator(keys)), QString(keys));
        }
        QCOMPARE(keysOfAccelerator("<Shift><Primary>s"), QString("Ctrl+Shift+S"));
        QVERIFY(keysOfAccelerator("").isEmpty());
        QVERIFY(keysOfAccelerator("<Unknown>s").isEmpty());
        const auto page =
            appKeys("[('toggle-palette', {'shortcuts': <['<Control>space', '<Alt>b']>, "
                    "'description': <'Show it'>}), ('record', {'shortcuts': <@as []>, "
                    "'description': <'Record'>})]");
        QCOMPARE(page.size(), 2);
        QCOMPARE(page.value("toggle-palette"), QString("<Control>space"));
        QCOMPARE(page.value("record"), QString());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void learnsWhatWordsMean() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("palette.json");
        PaletteStore store(path);
        QVERIFY(!store.hasLearned());
        store.learn("Cal", "app:calendar");
        store.learn("cal", "app:calendar");
        store.learn("cal", "app:calculator");
        QVERIFY(store.learnedScore("cal", "app:calendar") >
                store.learnedScore("cal", "app:calculator"));
        QCOMPARE(store.learnedScore("other", "app:calendar"), 0);
        for (int i = 0; i < 50; ++i) {
            store.learn("cal", "app:calendar");
        }
        QVERIFY(store.learnedScore("cal", "app:calendar") <= 60); // Never over an exact name.
        store.setFallbackOrder({"web", "files"});
        store.setFallbackOff("web", true);
        store.setAlias("app:calendar", " my   week ");
        const PaletteStore again(path);
        QVERIFY(again.learnedScore("cal", "app:calculator") > 0);
        QCOMPARE(again.fallbackOrder(), (QStringList{"web", "files"}));
        QCOMPARE(again.fallbacksOff(), QStringList{"web"});
        QCOMPARE(again.alias("app:calendar"), QString("my week"));
        QVERIFY(!QJsonDocument(store.data()).toJson().contains("learned"));
        store.forgetLearned();
        QVERIFY(!PaletteStore(path).hasLearned());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void readsScriptModes() {
        QCOMPARE(scriptMode("inline"), ScriptMode::Inline);
        QCOMPARE(scriptMode("compact"), ScriptMode::Compact);
        QCOMPARE(scriptMode("silent"), ScriptMode::Silent);
        QCOMPARE(scriptMode("anything"), ScriptMode::Full);
        QCOMPARE(refreshSeconds("5m"), 300);
        QCOMPARE(refreshSeconds("1s"), 10);
        QCOMPARE(refreshSeconds("99999d"), 30 * 86'400);
        QCOMPARE(refreshSeconds("5 minutes"), 0);
        const ScriptArgument argument = scriptArgument(
            R"({"type": "password", "placeholder": "Key", "optional": true, "percentEncoded": true})");
        QVERIFY(argument.secret && argument.optional && argument.encoded);
    }

    void sizesAndMovesCards() {
        QCOMPARE(cardSize("media:2 ext:a:b:3", "media"), 2);
        QCOMPARE(cardSize("media:2 ext:a:b:3", "ext:a:b"), 3);
        QCOMPARE(cardSize("media:2 next:9 focus:x", "next"), 3);
        QCOMPARE(cardSize("media:2 next:9 focus:x", "focus"), 1);
        QCOMPARE(cardSize("", "media"), 1);
        QCOMPARE(withCardSize("media:2", "media", 1), QString("media:3"));
        QCOMPARE(withCardSize("media:3 next:2", "media", 1), QString("next:2 media:3"));
        QCOMPARE(withCardSize("media:2 next:2", "media", -1), QString("next:2"));
        // "notes" has nothing to show: it is passed.
        const QStringList chosen{"next", "notes", "media", "focus"};
        const QStringList shown{"next", "media", "focus"};
        QCOMPARE(withCardMoved(chosen, shown, "media", -1),
                 (QStringList{"media", "next", "notes", "focus"}));
        QCOMPARE(withCardMoved(chosen, shown, "next", 1),
                 (QStringList{"notes", "media", "next", "focus"}));
        QCOMPARE(withCardMoved(chosen, shown, "next", -1), chosen);
        QCOMPARE(withCardMoved(chosen, shown, "gone", 1), chosen);
    }

    void startsOverOnADamagedFile() {
        const QTemporaryDir dir;
        QFile file(dir.filePath("palette.json"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{not json");
        file.close();
        QVERIFY(PaletteStore(file.fileName()).favorites().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestPaletteCore)
#include "test_palette_core.moc"
