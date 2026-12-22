// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/leftovers.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

using daylayer::core::leftoverFolders;
using daylayer::core::leftoverNames;

using namespace Qt::StringLiterals;

class TestLeftovers : public QObject {
    Q_OBJECT

private slots:
    static void names() {
        QCOMPARE(leftoverNames(u"org.gnome.Nautilus.desktop"_s, u"/usr/bin/nautilus"_s),
                 QStringList({u"org.gnome.nautilus"_s, u"nautilus"_s}));
        QCOMPARE(leftoverNames(u"code.desktop"_s, u"/usr/share/code/code"_s),
                 QStringList({u"code"_s}));
        // Names many apps share, and short ones, are never used.
        QCOMPARE(leftoverNames(u"org.example.Applications.desktop"_s, u"sh"_s),
                 QStringList({u"org.example.applications"_s}));
        QCOMPARE(leftoverNames(u"vi.desktop"_s, u"/usr/bin/env"_s), QStringList());
        QCOMPARE(leftoverNames(u"org.gnome.Settings.desktop"_s, u"gnome-control-center"_s),
                 QStringList({u"org.gnome.settings"_s, u"gnome-control-center"_s}));
    }

    static void folders() {
        const QTemporaryDir home;
        QVERIFY(home.isValid());
        const QDir dir(home.path());
        for (const QString& path : {u".config/Code"_s, u".config/Codex"_s, u".cache/code"_s,
                                    u".local/share/other"_s, u".config/nautilus"_s}) {
            QVERIFY(dir.mkpath(path));
        }
        QVERIFY(QFile::link(dir.filePath(u".config/Code"_s), dir.filePath(u".cache/CODE"_s)));
        const QStringList roots{dir.filePath(u".config"_s), dir.filePath(u".cache"_s),
                                dir.filePath(u".local/share"_s), dir.filePath(u"missing"_s)};
        // Exact names only, not "Codex"; links are left alone.
        QCOMPARE(leftoverFolders({u"code"_s}, roots),
                 QStringList({dir.filePath(u".config/Code"_s), dir.filePath(u".cache/code"_s)}));
        QCOMPARE(leftoverFolders({}, roots), QStringList());
    }
};

QTEST_GUILESS_MAIN(TestLeftovers)
#include "test_leftovers.moc"
