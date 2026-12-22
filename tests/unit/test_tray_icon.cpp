// SPDX-License-Identifier: GPL-3.0-or-later
#include "tray_icon.h"

#include <QTest>

using namespace Qt::StringLiterals;
using daylayer::app::TrayIcon;
using daylayer::app::TrayMenuAdaptor;
using daylayer::app::TrayMenuItem;

class TestTrayIcon : public QObject {
    Q_OBJECT

private slots:
    void menuIsMadeAnew();
};

namespace {

QList<TrayMenuItem> childrenOf(TrayMenuAdaptor& menu) {
    TrayMenuItem layout;
    (void)menu.GetLayout(0, -1, {}, layout);
    QList<TrayMenuItem> children;
    for (const QVariant& child : std::as_const(layout.children)) {
        children.append(child.value<TrayMenuItem>());
    }
    return children;
}

} // namespace

void TestTrayIcon::menuIsMadeAnew() {
    QStringList clips{u"first_copy"_s};
    QStringList ran;
    TrayIcon icon({.id = u"test"_s, .title = {}, .icon = {}}, nullptr, [&] {
        QList<TrayIcon::Entry> entries;
        for (const QString& clip : std::as_const(clips)) {
            entries.append(
                {.title = clip, .run = [&ran, clip](const QString&) { ran.append(clip); }});
        }
        entries << TrayIcon::Entry{} << TrayIcon::Entry{.title = u"Only told"_s, .run = {}};
        return entries;
    });
    QVERIFY(icon.isMenuOnly());
    QObject parent;
    TrayMenuAdaptor menu(&parent, icon);

    const QList<TrayMenuItem> before = childrenOf(menu); // Also without AboutToShow().
    QCOMPARE(before.size(), 3);
    QCOMPARE(before.at(0).properties.value(u"label"_s).toString(), u"first__copy"_s);
    QCOMPARE(before.at(1).properties.value(u"type"_s).toString(), u"separator"_s);
    QVERIFY(!before.at(2).properties.value(u"enabled"_s).toBool());

    clips.prepend(u"second"_s);
    QVERIFY(menu.AboutToShow(0));
    const QList<TrayMenuItem> after = childrenOf(menu);
    QCOMPARE(after.size(), 4);
    QVERIFY(after.constFirst().id >
            before.constLast().id); // Desktops keep what they know of an id.

    menu.Event(before.at(0).id, u"clicked"_s, {}, 0); // Of the menu that is gone.
    menu.Event(after.at(3).id, u"clicked"_s, {}, 0);
    QVERIFY(ran.isEmpty());
    menu.Event(after.at(1).id, u"clicked"_s, {}, 0);
    QCOMPARE(ran, QStringList{u"first_copy"_s});
}

QTEST_GUILESS_MAIN(TestTrayIcon)
#include "test_tray_icon.moc"
