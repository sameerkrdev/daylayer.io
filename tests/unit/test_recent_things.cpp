// SPDX-License-Identifier: GPL-3.0-or-later
// What Home and the video editor offer to go on with.
#include "recent_things.h"

#include <QTest>

using namespace Qt::StringLiterals;
using daylayer::app::newestOfEach;
using daylayer::app::RecentThing;
using daylayer::app::RecentThings;

class TestRecentThings : public QObject {
    Q_OBJECT

private slots:
    void newestOfEachKindFirst();
    void findsByName();
};

namespace {

RecentThing thing(const QString& kind, const QString& title, int minutesAgo) {
    static const QDateTime now = QDateTime::currentDateTime();
    RecentThing result;
    result.kind = kind;
    result.path = u"/x/"_s + title;
    result.title = title;
    result.when = now.addSecs(-60LL * minutesAgo);
    return result;
}

QStringList titles(const QList<RecentThing>& things) {
    QStringList result;
    for (const RecentThing& one : things) {
        result << one.title;
    }
    return result;
}

} // namespace

void TestRecentThings::newestOfEachKindFirst() {
    const QList<RecentThing> things{
        thing(u"note"_s, u"n1"_s, 1), thing(u"note"_s, u"n2"_s, 2), thing(u"note"_s, u"n3"_s, 3),
        thing(u"screenshot"_s, u"s"_s, 60), thing(u"project"_s, u"p"_s, 50)};
    // Three notes are newer, but the others are not pushed out.
    QCOMPARE(titles(newestOfEach(things, 4)), QStringList({u"n1"_s, u"n2"_s, u"p"_s, u"s"_s}));
    QCOMPARE(titles(newestOfEach(things, 1)), QStringList{u"n1"_s});
    QCOMPARE(newestOfEach(things, 9).size(), 5);
    QVERIFY(newestOfEach({}, 4).isEmpty());
}

void TestRecentThings::findsByName() {
    RecentThings& recent = RecentThings::instance();
    recent.add([] {
        return QList<RecentThing>{thing(u"download"_s, u"Old lake walk"_s, 9),
                                  thing(u"download"_s, u"Walk by the Lake"_s, 1),
                                  thing(u"download"_s, u"Lake"_s, 2),
                                  thing(u"note"_s, u"Lake walk"_s, 0)};
    });
    QCOMPARE(titles(recent.named({u"lake"_s, u"walk"_s}, {u"download"_s}, 4)),
             QStringList({u"Walk by the Lake"_s, u"Old lake walk"_s}));
    QCOMPARE(recent.named({u"lake"_s}, {u"download"_s}, 2).size(), 2);
}

QTEST_GUILESS_MAIN(TestRecentThings)
#include "test_recent_things.moc"
