// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/look/bar_order.h"
#include "core/look/look_file.h"
#include "core/look/look_settings.h"
#include "core/look/sun.h"
#include "core/look/theme_scan.h"

#include <QDir>
#include <QFile>
#include <QSet>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>
#include <QXmlStreamReader>
#include <QtNumeric>

#include <cmath>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

// Written with ' for ", as moc loses its way in raw strings full of quotes.
QByteArray quoted(QByteArray json) {
    return json.replace('\'', '"');
}

bool write(const QString& path, const QByteArray& data) {
    QFile file(path);
    return QDir().mkpath(path.section(u'/', 0, -2)) && file.open(QIODevice::WriteOnly) &&
           file.write(data) == data.size();
}

QDateTime utc(int month, int day, int hour, int minute = 0) {
    return {QDate(2026, month, day), QTime(hour, minute), QTimeZone::UTC};
}

} // namespace

class TestLook : public QObject {
    Q_OBJECT

private slots:
    void tableIsSound() {
        QSet<QString> seen;
        for (const LookSetting& setting : lookSettings()) {
            QVERIFY(!seen.contains(setting.id));
            seen.insert(setting.id);
            QCOMPARE(QString(setting.id).count(u'/'), 1);
        }
        const LookValues own = ownLookValues();
        for (auto it = own.begin(); it != own.end(); ++it) {
            const LookSetting* setting = lookSetting(it.key());
            QVERIFY(setting != nullptr);
            QVERIFY2(lookValue(*setting, it.value()).has_value(), qPrintable(it.key()));
        }
        QCOMPARE(own.value(u"daylayer.bar/opacity"_s).toInt(), 100);
        QCOMPARE(own.value(u"daylayer.blur/batteryOff"_s).toBool(), true);
    }

    void readsGsettings() {
        const LookValues values = readLookValues(
            u"org.gnome.desktop.interface color-scheme 'prefer-dark'\n"
            "org.gnome.desktop.interface font-name \"It's 11\"\n"
            "org.gnome.desktop.interface cursor-size 24\n"
            "org.gnome.desktop.interface text-scaling-factor 1.25\n"
            "org.gnome.settings-daemon.plugins.color night-light-temperature uint32 4030\n"
            "org.gnome.shell.extensions.dash-to-dock background-opacity 0.80000000000000004\n"
            "org.gnome.desktop.interface enable-animations 'true'\n"
            "org.gnome.desktop.interface gtk-key-theme 'Default'\n"
            "nonsense\n"_s);
        QCOMPARE(values.size(), 6);
        QCOMPARE(values.value(u"org.gnome.desktop.interface/color-scheme"_s).toString(),
                 u"prefer-dark"_s);
        QCOMPARE(values.value(u"org.gnome.desktop.interface/font-name"_s).toString(), u"It's 11"_s);
        QCOMPARE(values.value(u"org.gnome.settings-daemon.plugins.color/night-light-temperature"_s)
                     .toInt(),
                 4030);
        QCOMPARE(values.value(u"org.gnome.shell.extensions.dash-to-dock/background-opacity"_s)
                     .toDouble(),
                 0.8);
    }

    void writesGsettings() {
        const auto written = [](const QString& id, const QVariant& value) {
            return writtenLookValue(*lookSetting(id), value);
        };
        QCOMPARE(written(u"org.gnome.desktop.interface/font-name"_s, u"It's\\ 11"_s),
                 u"'It\\'s\\\\ 11'"_s);
        QCOMPARE(written(u"org.gnome.desktop.interface/text-scaling-factor"_s, 1.0), u"1.0"_s);
        QCOMPARE(written(u"org.gnome.desktop.interface/text-scaling-factor"_s, 1.1), u"1.1"_s);
        QCOMPARE(written(u"org.gnome.desktop.interface/cursor-size"_s, 32), u"32"_s);
        QCOMPARE(written(u"org.gnome.desktop.interface/enable-animations"_s, false), u"false"_s);
    }

    void checksValues_data() {
        QTest::addColumn<QString>("id");
        QTest::addColumn<QVariant>("value");
        QTest::addColumn<bool>("good");
        const auto row = [](const char* name, const QString& id, const QVariant& value, bool good) {
            QTest::newRow(name) << id << value << good;
        };
        const QString theme = u"org.gnome.desktop.interface/icon-theme"_s;
        const QString picture = u"org.gnome.desktop.background/picture-uri"_s;
        const QString font = u"org.gnome.desktop.interface/font-name"_s;
        const QString buttons = u"org.gnome.desktop.wm.preferences/button-layout"_s;
        row("a theme", theme, u"Yaru-dark"_s, true);
        row("a theme with a path", theme, u"../../tmp/x"_s, false);
        row("no theme", theme, QString(), false);
        row("no shell theme", u"daylayer.shell/theme"_s, QString(), true);
        row("a picture", picture, u"file:///home/a/b%20c.png"_s, true);
        row("a picture online", picture, u"https://example.org/a.png"_s, false);
        row("a picture on a server", picture, u"file://server/a.png"_s, false);
        row("a font", font, u"Ubuntu Sans 11"_s, true);
        row("a font without a size", font, u"Ubuntu Sans"_s, false);
        row("buttons", buttons, u"close,minimize:appmenu"_s, true);
        row("unknown buttons", buttons, u"close:run"_s, false);
        row("a colour", u"org.gnome.desktop.background/primary-color"_s, u"#12AbEf"_s, true);
        row("no colour", u"org.gnome.desktop.background/primary-color"_s, u"red"_s, false);
        row("in range", u"daylayer.bar/opacity"_s, 60.0, true);
        row("half", u"daylayer.bar/opacity"_s, 60.5, false);
        row("too much", u"daylayer.bar/opacity"_s, 101, false);
        row("not finite", u"org.gnome.desktop.interface/text-scaling-factor"_s, qQNaN(), false);
        row("a text for a number", u"daylayer.bar/opacity"_s, u"60"_s, false);
        row("a choice", u"daylayer.bar/clock"_s, u"left"_s, true);
        const QString order = u"daylayer.bar/order"_s;
        row("no order", order, QString(), true);
        row("an order", order, uR"({"left":["dateMenu"],"right":["tray:a"]})"_s, true);
        row("an order with another box", order, uR"({"top":["a"]})"_s, false);
        row("an order with a number", order, uR"({"left":[1]})"_s, false);
        row("no order at all", order, u"left"_s, false);
        row("two choices", u"daylayer.bar/clock"_s, u"left right"_s, false);
    }
    void checksValues() {
        QFETCH(const QString, id);
        QFETCH(const QVariant, value);
        QFETCH(const bool, good);
        const LookSetting* setting = lookSetting(id);
        QVERIFY(setting != nullptr);
        QCOMPARE(lookValue(*setting, value).has_value(), good);
    }

    void keepsAbsentBarItems() {
        const BarOrder before{{u"left"_s, {u"x"_s, u"a"_s, u"y"_s}}, {u"right"_s, {u"b"_s}}};
        const BarOrder shown{{u"left"_s, {u"b"_s}}, {u"right"_s, {u"a"_s}}};
        const BarOrder both = withAbsent(shown, before);
        QCOMPARE(both.value(u"left"_s), (QStringList{u"x"_s, u"y"_s, u"b"_s}));
        QCOMPARE(both.value(u"right"_s), QStringList{u"a"_s});
        QCOMPARE(readBarOrder(writtenBarOrder(both)), std::optional(both));
        QCOMPARE(writtenBarOrder({{u"left"_s, {}}}), QString());
        QCOMPARE(clockBox(both), QString());
        QCOMPARE(clockBox(withClockIn(both, u"center"_s)), u"center"_s);
        QCOMPARE(withClockIn(withClockIn(both, u"center"_s), u"right"_s).value(u"center"_s),
                 QStringList());
    }
    void lookGoesThroughAFile() {
        const QList<Look>& looks = builtInLooks();
        QCOMPARE(looks.size(), 6);
        for (const Look& look : looks) {
            const ReadLook read = lookFromJson(lookToJson(look));
            QCOMPARE(read.error, QString());
            QCOMPARE(read.look.name, look.name);
            QCOMPARE(read.look.values, look.values);
        }
    }

    void lookIsStrict_data() {
        QTest::addColumn<QByteArray>("json");
        const auto file = [](const QByteArray& rest) {
            return quoted("{'daylayerLook': 1, " + rest + "}");
        };
        QTest::newRow("not JSON") << QByteArray("text");
        QTest::newRow("no marker") << quoted("{'name': 'A', 'settings': {}}");
        QTest::newRow("no name") << file("'settings': {'daylayer.bar/opacity': 50}");
        QTest::newRow("no settings") << file("'name': 'A'");
        QTest::newRow("unknown field")
            << file("'name': 'A', 'run': 'x', 'settings': {'daylayer.bar/opacity': 50}");
        QTest::newRow("unknown setting")
            << file("'name': 'A', 'settings': {'org.gnome.shell/enabled-extensions': 'x'}");
        QTest::newRow("a setting that no look has")
            << file("'name': 'A', 'settings': {'org.gnome.mutter/center-new-windows': true}");
        QTest::newRow("bad value")
            << file("'name': 'A', 'settings': {'daylayer.bar/opacity': 500}");
        QTest::newRow("too large") << QByteArray(kLargestLook + 1, ' ');
    }
    void lookIsStrict() {
        QFETCH(const QByteArray, json);
        const ReadLook read = lookFromJson(json);
        QVERIFY(!read.error.isEmpty());
        QVERIFY(read.look.values.isEmpty());
    }

    void findsAccent() {
        QCOMPARE(accentOf(QList<quint32>(100, 0xFF2050E0)), u"blue"_s);
        QCOMPARE(accentOf(QList<quint32>(100, 0xFF808080)), u"slate"_s);
        QCOMPARE(accentOf({}), u"slate"_s);
        QCOMPARE(accentOf(QList<quint32>(70, 0xFF777777) + QList<quint32>(30, 0xFF20A030)),
                 u"green"_s);
        QCOMPARE(accentHex(u"blue"_s), u"#3584E4"_s);
        QCOMPARE(accentHex(u"brown"_s), QString());
    }

    void splitsFonts() {
        const FontChoice font = fontFrom(u"Ubuntu Sans Bold 11.5"_s);
        QCOMPARE(font.family, u"Ubuntu Sans Bold"_s);
        QCOMPARE(font.size, 11.5);
        QCOMPARE(writtenFont(font), u"Ubuntu Sans Bold 11.5"_s);
        QCOMPARE(fontFrom(u"Font 3270, 10"_s).family, u"Font 3270"_s);
        QCOMPARE(fontFrom(u"Cantarell"_s).family, u"Cantarell"_s);
        QCOMPARE(fontFrom(QString()).family, QString());
    }

    void writesSlideshows() {
        QVERIFY(slideshowXml({}, 60).isEmpty());
        QXmlStreamReader xml(slideshowXml({u"/a & b.png"_s, u"/<c>.png"_s}, 60));
        QStringList files;
        while (!xml.atEnd()) {
            if (xml.readNext() == QXmlStreamReader::StartElement && xml.name() == u"file") {
                files.append(xml.readElementText());
            }
        }
        QVERIFY(!xml.hasError());
        QCOMPARE(files, QStringList({u"/a & b.png"_s, u"/<c>.png"_s}));
    }

    void findsPlaces() {
        const QByteArray zones = "#code\tcoordinates\tTZ\n"
                                 "US\t+404251-0740023\tAmerica/New_York\tEastern\n"
                                 "DE\t+5230+01322\tEurope/Berlin\tmost of Germany\n";
        const auto york = placeFrom(u"new york"_s, zones);
        QVERIFY(york.has_value());
        QVERIFY(std::abs(york->latitude - 40.714) < 0.01);
        QVERIFY(std::abs(york->longitude + 74.006) < 0.01);
        QCOMPARE(placeFrom(u" 52.5, -13.4 "_s, zones).value_or(Place()).longitude, -13.4);
        QVERIFY(!placeFrom(u"99, 13"_s, zones).has_value());
        QVERIFY(!placeFrom(u"Atlantis"_s, zones).has_value());
        QVERIFY(!placeFrom(QString(), zones).has_value());
    }

    void followsTheSun() {
        const Place berlin{.latitude = 52.5, .longitude = 13.37};
        QVERIFY(isSunDown(utc(6, 21, 0), berlin));
        QVERIFY(!isSunDown(utc(6, 21, 12), berlin));
        // 21 June in Berlin: up at 02:43, down at 19:33 UTC. Four minutes are near enough.
        QVERIFY(std::abs(nextSunChange(utc(6, 21, 0), berlin).secsTo(utc(6, 21, 2, 43))) < 240);
        QVERIFY(std::abs(nextSunChange(utc(6, 21, 12), berlin).secsTo(utc(6, 21, 19, 33))) < 240);
        // No night in the north then, and no day in winter.
        const Place tromso{.latitude = 69.65, .longitude = 18.96};
        QVERIFY(!isSunDown(utc(6, 21, 0), tromso));
        QCOMPARE(nextSunChange(utc(6, 21, 0), tromso), utc(6, 22, 0));
        QVERIFY(isSunDown(utc(12, 21, 11), tromso));
    }

    void findsThemes() {
        const QTemporaryDir home;
        const QString path = home.path();
        QVERIFY(write(path + u"/Icons/index.theme"_s,
                      "[Icon Theme]\nName=I\nInherits=Parent\nDirectories=16/places,48/places\n"
                      "[16/places]\nSize=16\n[48/places]\nSize=48\n"));
        QVERIFY(write(path + u"/Icons/16/places/folder.png"_s, "x"));
        QVERIFY(write(path + u"/Icons/48/places/folder.svg"_s, "x"));
        QVERIFY(write(path + u"/Parent/index.theme"_s,
                      "[Icon Theme]\nHidden=true\nDirectories=48/a\n[48/a]\nSize=48\n"));
        QVERIFY(write(path + u"/Parent/48/a/trash.png"_s, "x"));
        QVERIFY(write(path + u"/Arrow/cursors/default"_s, "x"));
        QVERIFY(write(path + u"/Glass/gnome-shell/gnome-shell.css"_s, "x"));
        QCOMPARE(themesIn(ThemeKind::Icons, {path}), QStringList{u"Icons"_s});
        QCOMPARE(themesIn(ThemeKind::Cursors, {path}), QStringList{u"Arrow"_s});
        QCOMPARE(themesIn(ThemeKind::Shell, {path}), QStringList{u"Glass"_s});
        QCOMPARE(themesIn(ThemeKind::Gtk, {path}), QStringList());
        QCOMPARE(themeIcon(u"Icons"_s, u"folder"_s, {path}),
                 path + u"/Icons/48/places/folder.svg"_s);
        QCOMPARE(themeIcon(u"Icons"_s, u"trash"_s, {path}), path + u"/Parent/48/a/trash.png"_s);
        QCOMPARE(themeIcon(u"Icons"_s, u"none"_s, {path}), QString());
        QCOMPARE(shellThemeFile(u"Glass"_s, {path}),
                 path + u"/Glass/gnome-shell/gnome-shell.css"_s);
        QCOMPARE(shellThemeFile(u"../Glass"_s, {path}), QString());
    }
};

QTEST_GUILESS_MAIN(TestLook)
#include "test_look.moc"
