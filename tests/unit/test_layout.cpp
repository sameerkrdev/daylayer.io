// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/window/layout.h"

#include <QTest>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

const QRect kArea(100, 40, 1000, 800);
const QRect kWindow(200, 140, 400, 300);

QRect place(const QString& text) {
    const auto parsed = parsePlace(text);
    return parsed ? placedFrame(*parsed, kWindow, kArea) : QRect();
}

daylayer::core::WorkspaceWindow window(const QString& app) {
    return {.app = app, .argument = {}, .screen = {}, .place = {}};
}

} // namespace

class TestLayout : public QObject {
    Q_OBJECT

private slots:
    static void ownPlaces() {
        QCOMPARE(place(u"50% x 100% right"_s), QRect(600, 40, 500, 800));
        QCOMPARE(place(u"500x400 Centre"_s), QRect(350, 240, 500, 400));
        QCOMPARE(place(u"* x 100%"_s), QRect(200, 40, 400, 800));
        QCOMPARE(place(u"bottom left"_s), QRect(100, 540, 400, 300));
        QCOMPARE(place(u"left bottom"_s), place(u"bottom-left"_s));
        QCOMPARE(place(u"+50 -10%"_s), QRect(250, 60, 400, 300));
        QCOMPARE(place(u"50%x50% top left +25%, +10"_s), QRect(350, 50, 500, 400));
        // It stays on the screen.
        QCOMPARE(place(u"9000x9000 right +500 +0"_s), kArea);
    }

    static void ownPlacesOnAScreen() {
        const auto named = parsePlace(u"50%x50% left screen hdmi-1"_s);
        QCOMPARE(named.value_or(OwnPlace()).screen, u"HDMI-1"_s);
        QCOMPARE(named.value_or(OwnPlace()).anchor, u"left"_s);
        QCOMPARE(parsePlace(u"screen 2"_s).value_or(OwnPlace()).anchor, u"center"_s);
    }

    static void placesFromValues() {
        const auto from = [](const QString& size, const QString& where, const QString& screen) {
            const auto parsed = placeFromValues(size, where, screen);
            return parsed ? placedFrame(*parsed, kWindow, kArea) : QRect();
        };
        QCOMPARE(from(u"50%x100%"_s, u"right"_s, {}), place(u"50% x 100% right"_s));
        QCOMPARE(from({}, u"top left +10 +20"_s, {}), place(u"top left +10 +20"_s));
        QCOMPARE(placeFromValues(u"800x600"_s, {}, u"hdmi-1"_s).value_or(OwnPlace()).screen,
                 u"HDMI-1"_s);
        QVERIFY(!placeFromValues({}, {}, {}));
        QVERIFY(!placeFromValues(u"right"_s, {}, {}));
        QVERIFY(!placeFromValues({}, u"50%x50%"_s, {}));
        QVERIFY(!placeFromValues({}, u"left"_s, u"2 top"_s));
        QVERIFY(!placeFromValues(u"50%x50% screen 2"_s, {}, {}));
    }

    static void nonsenseIsRefused() {
        for (const QString& text :
             {u""_s, u"sideways"_s, u"50%"_s, u"0x100"_s, u"left; rm"_s, u"50x50x50 left"_s}) {
            QVERIFY2(!parsePlace(text), qPrintable(text));
        }
    }

    static void builtInCommandsAsText() {
        QCOMPARE(placeOf(u"left"_s), u"50%x100% top left"_s);
        QCOMPARE(placeOf(u"bottom-right"_s), u"50%x50% top left +50% +50%"_s);
        QCOMPARE(placeOf(u"center-third"_s), u"33.33%x100% top left +33.33% +0%"_s);
        QCOMPARE(place(placeOf(u"right"_s)), QRect(600, 40, 500, 800));
        QVERIFY(placeOf(u"maximize-height"_s).isEmpty()); // Depends on the window.
        QVERIFY(placeOf(u"larger"_s).isEmpty());
        QVERIFY(placeOf(u"close"_s).isEmpty());
    }

    static void booksAreReadBack() {
        const WindowBook book{
            .commands = {{.name = u"Wide"_s, .place = u"80%x100% left"_s}},
            .workspaces = {{.name = u"Work"_s,
                            .others = u"minimize"_s,
                            .windows = {{.app = u"a.desktop"_s,
                                         .argument = u"https://example.com"_s,
                                         .screen = u"DP-1"_s,
                                         .place = QRectF(0, 0, 0.5, 1),
                                         .maximized = true,
                                         .desktop = 2}},
                            .monitors = {u"Dell 1"_s},
                            .variants = {{.monitors = {u"DP-1"_s, u"A"_s}, .windows = {}}}}},
            .layouts = {{.id = u"mine"_s,
                         .name = u"Writing"_s,
                         .zones = {{0, 0, 0.7, 1}, {0.7, 0, 0.3, 1}}}},
            .screenLayouts = {{u"Dell 1"_s, u"mine"_s}},
            .deskLayouts = {{u"Dell 1"_s, QMap<int, QString>{{2, u"halves"_s}}}}};
        QCOMPARE(windowBook(toJson(book)), std::optional(book));
        QVERIFY(!windowBook("not json"));
        QVERIFY(!windowBook("[]"));
    }

    // A file from before 2026-12-22, and a layout with places outside the screen.
    static void olderAndBrokenBooks() {
        const WindowBook old =
            windowBook(R"({"layouts": [{"name": "Work", "windows": [{"app": "a"}]}],
            "zoneLayouts": [{"id": "x", "name": "X", "zones": [[0, 0, 2, 1]]}]})")
                .value_or(WindowBook());
        QCOMPARE(old.workspaces.value(0).windows.value(0).place, QRectF(0, 0, 1, 1));
        QVERIFY(old.layouts.isEmpty());
    }

    static void aLayoutPerDesktop() {
        WindowBook book;
        book.screenLayouts.insert(u"A"_s, u"halves"_s);
        book.deskLayouts[u"A"_s].insert(1, u"mine"_s);
        QCOMPARE(layoutFor(book, u"A"_s, 1, true), u"mine"_s);
        QCOMPARE(layoutFor(book, u"A"_s, 0, true), u"halves"_s);
        QCOMPARE(layoutFor(book, u"A"_s, 1, false), u"halves"_s);
        QVERIFY(layoutFor(book, u"B"_s, 1, true).isEmpty());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void layoutsAreGivenToOthers() {
        const QList<daylayer::core::ZoneLayout> layouts{
            {.id = u"mine"_s, .name = u"Writing"_s, .zones = {{0, 0, 0.7, 1}, {0.7, 0, 0.3, 1}}}};
        const QByteArray json = layoutsToJson(layouts);
        QVERIFY(!json.contains("mine"));
        const auto read = layoutsFromJson(json);
        QCOMPARE(read.size(), 1);
        QCOMPARE(read.constFirst().name, u"Writing"_s);
        QCOMPARE(read.constFirst().zones, layouts.constFirst().zones);
        QVERIFY(read.constFirst().id.isEmpty());
        QVERIFY(layoutsFromJson("no").isEmpty());
        QVERIFY(layoutsFromJson(toJson(WindowBook())).isEmpty());
    }

    // Outside the screen, without a name, too small, and one that is fine with a long name.
    static void foreignLayoutsAreChecked() {
        const auto read = layoutsFromJson(
            R"({"daylayerLayouts": 1, "layouts": [{"name": "A", "zones": [[0, 0, 2, 1]]},
            {"zones": [[0, 0, 1, 1]]}, {"name": "B", "zones": [[0, 0, 0.001, 1]]}, 7,
            {"name": "  C   c ", "zones": [[0, 0, 1, 1]]}]})");
        QCOMPARE(read.size(), 1);
        QCOMPARE(read.constFirst().name, u"C c"_s);
    }

    static void aWorkspacePerSetOfScreens() {
        const daylayer::core::Workspace workspace{
            .name = u"Work"_s,
            .others = {},
            .windows = {window(u"both"_s)},
            .monitors = {u"A"_s, u"B"_s},
            .variants = {{.monitors = {u"A"_s}, .windows = {window(u"alone"_s)}}}};
        QCOMPARE(windowsFor(workspace, {u"B"_s, u"A"_s}).value(0).app, u"both"_s);
        QCOMPARE(windowsFor(workspace, {u"A"_s}).value(0).app, u"alone"_s);
        QCOMPARE(windowsFor(workspace, {u"C"_s}).value(0).app, u"both"_s);
    }

    static void partsOfAScreen() {
        const QRectF part = partOf({600, 40, 500, 800}, kArea);
        QCOMPARE(part, QRectF(0.5, 0, 0.5, 1));
        QCOMPARE(partIn(part, {0, 0, 1921, 1080}), QRect(961, 0, 960, 1080));
        QCOMPARE(partIn({-1, -1, 9, 9}, kArea), kArea);
    }

    static void windowsAreMatchedOnce() {
        const QStringList open{u"b"_s, u"a"_s, u"a"_s};
        QCOMPARE(matchWindows({u"a"_s, u"b"_s, u"a"_s, u"a"_s}, open, {}),
                 (QList<int>{1, 0, 2, -1}));
        QCOMPARE(matchWindows({u"a"_s}, open, {false, false, true}), QList<int>{2});
    }
};

QTEST_APPLESS_MAIN(TestLayout)
#include "test_layout.moc"
