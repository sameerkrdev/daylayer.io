// SPDX-License-Identifier: GPL-3.0-or-later
// What the settings window's search finds, and how pages glide on.
#include "core/ui/momentum.h"
#include "core/ui/settings_index.h"

#include <QDirIterator>
#include <QFile>
#include <QTest>

#include <algorithm>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

class TestSettingsUi : public QObject {
    Q_OBJECT

private slots:
    void findsSettingsOfThePages();
    void readsRowsAndLists();
    void glidesOnAndStops();
    void restsWhenTheFingersRested();
};

void TestSettingsUi::findsSettingsOfThePages() {
    QHash<QString, QString> sources;
    QDirIterator files(QStringLiteral(DAYLAYER_QML), {u"*.qml"_s}, QDir::Files,
                       QDirIterator::Subdirectories);
    while (files.hasNext()) {
        QFile file(files.next());
        QVERIFY(file.open(QIODevice::ReadOnly));
        sources.insert(files.fileInfo().completeBaseName(), QString::fromUtf8(file.readAll()));
    }
    const QList<SettingPlace> found = settingsIndex(sources);
    QVERIFY2(found.size() > 150, qPrintable(QString::number(found.size())));
    const auto snap = std::ranges::find_if(found, [](const SettingPlace& place) {
        return place.title == u"Snap windows when I drag them to an edge";
    });
    QVERIFY(snap != found.end());
    QCOMPARE(snap->page, u"arrange"_s);
    QCOMPARE(snap->file, u"ArrangeSettings"_s);
    QVERIFY(snap->description.startsWith(u"Sides make halves"));
    // The AI's settings are on pages of their own.
    const auto on = [&found](QStringView page, QStringView title) {
        return std::ranges::any_of(found, [&](const SettingPlace& place) {
            return place.page == page && place.title == title;
        });
    };
    QVERIFY(!on(u"dictation", u"%1. %2"));
    QVERIFY(on(u"ai", u"Save chats"));
    QVERIFY(on(u"aiModels", u"Add a server or service"));
    QVERIFY(on(u"aiPresets", u"Import and export"));
    QVERIFY(on(u"aiServers", u"MCP servers"));
    QVERIFY(on(u"aiSkills", u"Skills"));
    QVERIFY(on(u"aiAutomations", u"Automations"));
    QVERIFY(on(u"dictation", u"Keys while it listens"));
    QVERIFY(on(u"appearance", u"Interface size"));
    QVERIFY(on(u"general", u"Currency"));
}

void TestSettingsUi::readsRowsAndLists() {
    const QHash<QString, QString> sources{
        {u"SettingsWindow"_s, u"Window {\n    property var own: ({\n            some: somePage\n"
                              "        })\n    Component {\n        id: somePage\n\n"
                              "        SomePage {}\n    }\n}\n"_s},
        {u"SomePage"_s, u"Column {\n    SettingRow {\n        title: qsTr(\"Say \\\"hi\\\"\")\n"
                        "        Toggle {\n            title: qsTr(\"Not this\")\n        }\n"
                        "    }\n    Other {}\n}\n"_s},
        {u"Other"_s, u"Column {\n    property var all: [\n        {\n"
                     "            name: qsTr(\"Listed\")\n        }\n    ]\n}\n"_s}};
    const QList<SettingPlace> found = settingsIndex(sources);
    QCOMPARE(found.size(), 2);
    QCOMPARE(found.at(0).title, u"Say \"hi\""_s);
    QCOMPARE(found.at(1).title, u"Listed"_s);
    QCOMPARE(found.at(1).page, u"some"_s);
}

void TestSettingsUi::glidesOnAndStops() {
    Momentum momentum;
    for (int at = 0; at <= 80; at += 10) {
        momentum.add(at, {1, -10});
    }
    QVERIFY(momentum.start(85));
    QPoint gone;
    int at = 85;
    int last = 1000;
    while (!momentum.isOver() && at < 5000) {
        at += 100;
        const QPoint step = momentum.step(at);
        QCOMPARE(step.x(), 0); // Straight down.
        QVERIFY(-step.y() <= last);
        last = -step.y();
        gone += step;
    }
    QVERIFY(at < 3000);
    QVERIFY(gone.y() < -250 && gone.y() > -330);
}

void TestSettingsUi::restsWhenTheFingersRested() {
    Momentum momentum;
    momentum.add(0, {0, 10});
    momentum.add(10, {0, 10});
    QVERIFY(!momentum.start(200));
    momentum.clear();
    QVERIFY(!momentum.start(200));
    QVERIFY(momentum.step(300).isNull());
}

QTEST_GUILESS_MAIN(TestSettingsUi)
#include "test_settings_ui.moc"
