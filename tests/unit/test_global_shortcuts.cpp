// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/linux/global_shortcuts.h"

#include <QTest>

using daylayer::platform::portalRequestPath;

class TestGlobalShortcuts : public QObject {
    Q_OBJECT

private slots:
    void requestPathFollowsPortalSpec() {
        QCOMPARE(portalRequestPath(":1.621", "daylayer42"),
                 QString("/org/freedesktop/portal/desktop/request/1_621/daylayer42"));
        QCOMPARE(portalRequestPath("1.7", "t"),
                 QString("/org/freedesktop/portal/desktop/request/1_7/t"));
    }
};

QTEST_GUILESS_MAIN(TestGlobalShortcuts)
#include "test_global_shortcuts.moc"
