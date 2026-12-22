// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/theme/theme.h"

#include <QFile>
#include <QJSEngine>
#include <QTest>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

// The value between two texts of a QML file, as JavaScript.
QVariant valueIn(const char* path, const QString& from, const QString& to) {
    QFile file(QString::fromUtf8(path));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QString text = QString::fromUtf8(file.readAll());
    const qsizetype start = text.indexOf(from) + from.size();
    return QJSEngine()
        .evaluate(u"("_s + text.sliced(start, text.indexOf(to, start) - start) + u")"_s)
        .toVariant();
}

ThemeColors colorsOf(const QVariant& map) {
    ThemeColors colors;
    const QVariantMap values = map.toMap();
    for (auto it = values.begin(); it != values.end(); ++it) {
        colors.insert(it.key(), it.value().toString());
    }
    return colors;
}

} // namespace

class TestTheme : public QObject {
    Q_OBJECT

private slots:
    void goesThroughAFile() {
        const Theme theme{.name = u"Dusk"_s, .dark = true, .colors = {{u"text"_s, u"#FFEEDD"_s}}};
        const ReadTheme read = themeFromJson(themeToJson(theme));
        QCOMPARE(read.error, QString());
        QCOMPARE(read.theme.name, theme.name);
        QVERIFY(read.theme.dark);
        QCOMPARE(read.theme.colors, theme.colors);
    }

    void isStrict_data() {
        QTest::addColumn<QByteArray>("json");
        // Written with ' for ", as moc loses its way in raw strings full of quotes.
        const auto quoted = [](QByteArray json) { return json.replace('\'', '"'); };
        const auto file = [&quoted](const QByteArray& rest) {
            return quoted("{'daylayerTheme': 1, " + rest + "}");
        };
        const QByteArray start = "'name': 'A', 'appearance': 'dark', ";
        QTest::newRow("not JSON") << QByteArray("text");
        QTest::newRow("no marker") << quoted("{" + start + "'colors': {'text': '#FFFFFF'}}");
        QTest::newRow("unknown field") << file(start + "'url': 'x', 'colors': {'text': '#FFFFFF'}");
        QTest::newRow("unknown colour") << file(start + "'colors': {'shadow': '#FFFFFF'}");
        QTest::newRow("a name for a value") << file(start + "'colors': {'text': 'white'}");
        QTest::newRow("code for a value") << file(start + "'colors': {'text': '#FFFFFF\\n;'}");
        QTest::newRow("no colours") << file(start + "'colors': {}");
        QTest::newRow("no name") << file(
            "'name': ' ', 'appearance': 'dark', 'colors': {'text': '#FFFFFF'}");
        QTest::newRow("line break in the name")
            << file("'name': 'A\\nB', 'appearance': 'dark', 'colors': {'text': '#FFFFFF'}");
        QTest::newRow("no look") << file(
            "'name': 'A', 'appearance': 'blue', 'colors': {'text': '#FFFFFF'}");
        QTest::newRow("too large") << QByteArray(100'000, ' ');
    }
    void isStrict() {
        QFETCH(const QByteArray, json);
        QVERIFY(!themeFromJson(json).error.isEmpty());
    }

    void measuresContrast() {
        QCOMPARE(contrastRatio(u"#000000"_s, u"#FFFFFF"_s), 21.0);
        QCOMPARE(contrastRatio(u"#FFFFFF"_s, u"#FFFFFF"_s), 1.0);
        QCOMPARE(contrastRatio(u"#767676"_s, u"#FFFFFF"_s), 4.54);
        QCOMPARE(contrastRatio(u"red"_s, u"#FFFFFF"_s), 1.0);
    }

    // The themes that come with Daylayer, straight from their QML file.
    void builtInThemesAreReadable_data() {
        QTest::addColumn<QVariantMap>("map");
        const QVariantList themes =
            valueIn(DAYLAYER_THEMES, u"property var builtIn: "_s, u"    // builtIn end"_s).toList();
        QVERIFY(themes.size() >= 5);
        for (const QVariant& theme : themes) {
            const QVariantMap map = theme.toMap();
            QTest::newRow(qPrintable(map.value(u"name"_s).toString())) << map;
        }
    }
    void builtInThemesAreReadable() {
        QFETCH(const QVariantMap, map);
        const Theme theme{.name = map.value(u"name"_s).toString(),
                          .dark = map.value(u"dark"_s).toBool(),
                          .colors = colorsOf(map.value(u"colors"_s))};
        QCOMPARE(themeFromJson(themeToJson(theme)).error, QString());
        QCOMPARE(theme.colors.size() + (theme.colors.contains(u"surfaceEnd"_s) ? 0 : 1),
                 themeColorNames().size());
        const QList<LowContrast> low = lowContrast(theme.colors);
        for (const LowContrast& pair : low) {
            QFAIL(qPrintable(pair.front + u'/' + pair.back));
        }
    }

    // The default look, colour by colour: a theme must never change it.
    void defaultLookStays() {
        const ThemeColors light{{u"canvas"_s, u"#F3F3F4"_s},   {u"side"_s, u"#FAFAFA"_s},
                                {u"surface"_s, u"#FFFFFF"_s},  {u"elevated"_s, u"#F4F4F4"_s},
                                {u"selected"_s, u"#E3E3E5"_s}, {u"fill"_s, u"#E5E5E5"_s},
                                {u"chip"_s, u"#FFFFFF"_s},     {u"text"_s, u"#1D1D1F"_s},
                                {u"muted"_s, u"#606060"_s},    {u"border"_s, u"#E0E0E0"_s},
                                {u"error"_s, u"#B42318"_s}};
        const ThemeColors dark{{u"canvas"_s, u"#121212"_s},   {u"side"_s, u"#1B1B1B"_s},
                               {u"surface"_s, u"#1A1A1A"_s},  {u"elevated"_s, u"#252525"_s},
                               {u"selected"_s, u"#303030"_s}, {u"fill"_s, u"#2E2E2E"_s},
                               {u"chip"_s, u"#5A5A5A"_s},     {u"text"_s, u"#FFFFFF"_s},
                               {u"muted"_s, u"#A5A5A5"_s},    {u"border"_s, u"#383838"_s},
                               {u"error"_s, u"#FF7A75"_s}};
        QVERIFY(themeFromJson(R"({"daylayerTheme": 1, "name": "G", "appearance": "dark",
                                  "colors": {"surfaceEnd": "#101418"}})")
                    .error.isEmpty());
        const QString end = u"\n    readonly"_s;
        QCOMPARE(colorsOf(valueIn(DAYLAYER_TOKENS, u"var lightColors: "_s, end)), light);
        QCOMPARE(colorsOf(valueIn(DAYLAYER_TOKENS, u"var darkColors: "_s, end)), dark);
    }
};

QTEST_GUILESS_MAIN(TestTheme)
#include "test_theme.moc"
