// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/desktop_entry.h"
#include "core/palette/fuzzy.h"
#include "core/palette/palette_store.h"
#include "core/palette/trigger.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace daylayer::core;

class TestPaletteCore : public QObject {
    Q_OBJECT

private slots:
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
