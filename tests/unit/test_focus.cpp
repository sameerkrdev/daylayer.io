// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/focus/focus.h"

#include <QTest>

using namespace daylayer::core;
using namespace Qt::StringLiterals;
using Phase = FocusClock::Phase;
using Event = FocusClock::Event;

namespace {

constexpr qint64 kMinute = 60'000;

FocusPlan plan(const QString& text) {
    return parseFocus(text, QDateTime(QDate(2026, 12, 22), QTime(15, 0)), 5)
        .value_or(FocusPlan{.goal = u"(none)"_s});
}

} // namespace

class TestFocus : public QObject {
    Q_OBJECT

private slots:
    static void lengths() {
        QCOMPARE(plan(u"50"_s).minutes, 50);
        QCOMPARE(plan(u"50 write the report"_s),
                 (FocusPlan{.goal = u"write the report"_s, .minutes = 50}));
        QCOMPARE(plan(u"1h 30m on mail"_s), (FocusPlan{.goal = u"mail"_s, .minutes = 90}));
        QCOMPARE(plan(u"1h30m"_s).minutes, 90);
        QCOMPARE(plan(u"for 2 hours"_s).minutes, 120);
    }

    static void untilATime() {
        QCOMPARE(plan(u"until 16:30 mail"_s), (FocusPlan{.goal = u"mail"_s, .minutes = 90}));
        QCOMPARE(plan(u"until 4:30pm"_s).minutes, 90);
        QCOMPARE(plan(u"until 2am"_s).minutes, 11 * 60);
    }

    static void roundsNoEndAndNonsense() {
        QCOMPARE(plan(u"4x25/10 study"_s),
                 (FocusPlan{.goal = u"study"_s, .minutes = 25, .rounds = 4, .breakMinutes = 10}));
        QCOMPARE(plan(u"no limit"_s), FocusPlan());
        QCOMPARE(plan(u"write the report"_s), FocusPlan{.goal = u"write the report"_s});
        for (const QString& text : {u""_s, u"0"_s, u"1441"_s, u"25h"_s, u"until 25"_s, u"4x0"_s}) {
            QVERIFY2(plan(text).goal == u"(none)", qPrintable(text));
        }
    }

    static void roundsAndBreaks() {
        FocusClock clock;
        clock.start({.goal = {}, .minutes = 25, .rounds = 2, .breakMinutes = 5}, 0);
        QCOMPARE(clock.advance(24 * kMinute), Event::None);
        QCOMPARE(clock.advance(25 * kMinute), Event::BreakStarted);
        QCOMPARE(clock.remaining(26 * kMinute), std::optional(4 * kMinute));
        QCOMPARE(clock.advance(30 * kMinute), Event::WorkStarted);
        QCOMPARE(clock.round(), 2);
        QCOMPARE(clock.worked(40 * kMinute), 35 * kMinute);
        QCOMPARE(clock.advance(55 * kMinute), Event::Over);
        QCOMPARE(clock.worked(60 * kMinute), 50 * kMinute);
    }

    static void pausesAndMoreTime() {
        FocusClock clock;
        clock.start({.goal = {}, .minutes = 10}, 0);
        clock.pause(4 * kMinute);
        QCOMPARE(clock.advance(60 * kMinute), Event::None);
        QCOMPARE(clock.remaining(60 * kMinute), std::optional(6 * kMinute));
        clock.resume(60 * kMinute);
        QVERIFY(clock.extend(5, 60 * kMinute));
        QVERIFY(!clock.extend(kMostFocusMinutes, 60 * kMinute));
        QCOMPARE(clock.remaining(61 * kMinute), std::optional(10 * kMinute));
        QCOMPARE(clock.worked(61 * kMinute), 5 * kMinute);
        QCOMPARE(clock.advance(71 * kMinute), Event::Over);
        QCOMPARE(clock.worked(71 * kMinute), 15 * kMinute);
    }

    static void noEnd() {
        FocusClock clock;
        clock.start({.goal = u"x"_s}, 0);
        QCOMPARE(clock.remaining(kMinute), std::nullopt);
        QVERIFY(!clock.extend(5, kMinute));
        QCOMPARE(clock.advance(600 * kMinute), Event::None);
        QCOMPARE(clock.advance(kMostFocusMinutes * kMinute), Event::Over);
        clock.stop();
        QCOMPARE(clock.phase(), Phase::Off);
    }

    static void appsAndCategories() {
        const QList<FocusApp> apps{
            {.id = u"org.mozilla.firefox.desktop"_s,
             .name = u"Firefox"_s,
             .categories = {u"WebBrowser"_s}},
            {.id = u"slack.desktop"_s, .name = u"Slack"_s, .categories = {u"InstantMessaging"_s}},
            {.id = u"steam.desktop"_s, .name = u"Steam"_s, .categories = {u"Game"_s}}};
        const QString own = u"Fun: Steam, slack\n"_s;
        QCOMPARE(focusApps(u"firefox\nSLACK.desktop\n\nunknown"_s, own, apps),
                 (QStringList{u"org.mozilla.firefox.desktop"_s, u"slack.desktop"_s}));
        QCOMPARE(focusApps(u"@games\n@social"_s, own, apps),
                 (QStringList{u"steam.desktop"_s, u"slack.desktop"_s}));
        QCOMPARE(focusApps(u"@Fun"_s, own, apps),
                 (QStringList{u"steam.desktop"_s, u"slack.desktop"_s}));
        QVERIFY(focusApps(u"@nothing"_s, own, apps).isEmpty());
        for (const QString& name : focusCategories()) {
            QCOMPARE(name, name.toLower());
        }
    }

    static void changesCategories() {
        const QString own = u"Work: Firefox, Files\n\nnonsense\nFun: Steam"_s;
        QCOMPARE(focusCategoriesIn(own),
                 (QList<FocusCategory>{{u"Work"_s, {u"Firefox"_s, u"Files"_s}},
                                       {u"Fun"_s, {u"Steam"_s}}}));
        QCOMPARE(withFocusCategory(own, u"Work"_s, {u"Job"_s, {u"Files"_s}}),
                 u"Job: Files\nFun: Steam"_s);
        QCOMPARE(withFocusCategory(own, {}, {u"New"_s, {u"Gimp"_s}}),
                 u"Work: Firefox, Files\nFun: Steam\nNew: Gimp"_s);
        QCOMPARE(withFocusCategory(own, u"Fun"_s, {}), u"Work: Firefox, Files"_s);
        QCOMPARE(checkCategoryName(u"New"_s, own), CategoryName::Good);
        QCOMPARE(checkCategoryName(u"  "_s, own), CategoryName::Empty);
        QCOMPARE(checkCategoryName(u"a: b"_s, own), CategoryName::Signs);
        QCOMPARE(checkCategoryName(u"work"_s, own), CategoryName::Taken);
        QCOMPARE(checkCategoryName(u"Games"_s, own), CategoryName::Taken);
    }

    static void knowsATimeAlone() {
        const QDateTime now(QDate(2026, 12, 22), QTime(12, 0));
        for (const QString& time :
             {QString(), u"50"_s, u"1h 30m"_s, u"until 16:30"_s, u"4x25/5"_s, u"no limit"_s}) {
            QVERIFY(daylayer::core::isFocusTime(time, now));
        }
        for (const QString& other : {u"50 report"_s, u"report"_s, u"until 25:00"_s, u"99x99"_s}) {
            QVERIFY(!daylayer::core::isFocusTime(other, now));
        }
    }
};

QTEST_APPLESS_MAIN(TestFocus)
#include "test_focus.moc"
