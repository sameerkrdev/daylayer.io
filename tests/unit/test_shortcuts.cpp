// SPDX-License-Identifier: GPL-3.0-or-later
// A built-in shortcut and the command that does the same show and change the same keys.
#include "shortcut_owner.h"

#include <QHash>
#include <QRegularExpression>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace daylayer;
using namespace Qt::StringLiterals;

class TestShortcuts : public QObject {
    Q_OBJECT

    [[nodiscard]] QString file() const { return m_folder.filePath(u"palette.json"_s); }
    QTemporaryDir m_folder;

private slots:
    void initTestCase() {
        QVERIFY(m_folder.isValid());
        QCoreApplication::setOrganizationName(u"daylayer"_s);
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_folder.path());
    }
    void init() {
        QSettings().clear();
        QFile::remove(file());
    }
    void showsTheSameKeysForBoth();
    void changesBothFromEitherSide();
    void takesKeysFromTheOther();
    void keepsKeysOfBefore();
    void doesNotClashWithItself();
    static void readyKeysAreFree();
};

void TestShortcuts::showsTheSameKeysForBoth() {
    const core::PaletteStore store(file());
    QCOMPARE(app::keysOf(store, u"capture-screenshot"_s), u"Ctrl+Alt+S"_s);
    QCOMPARE(app::keysOf(store, u"capture.screenshot"_s), u"Ctrl+Alt+S"_s);
    QCOMPARE(app::keysOf(store, u"toggle-palette"_s), u"Ctrl+Alt+Space"_s);
    QCOMPARE(app::keysOf(store, u"capture.code"_s), QString());
    QCOMPARE(app::keysOf(store, {}), QString());
}

void TestShortcuts::changesBothFromEitherSide() {
    core::PaletteStore store(file());
    app::setKeysOf(store, u"capture.screenshot"_s, u"Take a screenshot"_s, u"F5"_s);
    QCOMPARE(app::keysOf(store, u"capture-screenshot"_s), u"F5"_s);
    QVERIFY(store.shortcuts().isEmpty()); // Kept once.
    app::setKeysOf(store, u"capture-screenshot"_s, {}, {});
    QCOMPARE(app::keysOf(store, u"capture.screenshot"_s), QString());
}

void TestShortcuts::takesKeysFromTheOther() {
    core::PaletteStore store(file());
    app::setKeysOf(store, u"capture.code"_s, u"Code screenshot"_s, u"Ctrl+Alt+S"_s);
    QCOMPARE(app::keysOf(store, u"capture.code"_s), u"Ctrl+Alt+S"_s);
    QCOMPARE(app::keysOf(store, u"capture.screenshot"_s), QString());
    app::setKeysOf(store, u"capture-screenshot"_s, {}, u"Ctrl+Alt+S"_s);
    QCOMPARE(app::keysOf(store, u"capture.code"_s), QString());
}

void TestShortcuts::keepsKeysOfBefore() {
    core::PaletteStore store(file());
    store.setShortcut({.id = u"capture.screenshot"_s, .title = {}, .keys = u"F6"_s});
    QCOMPARE(app::keysOf(store, u"capture.screenshot"_s), u"Ctrl+Alt+S"_s);
    QSettings().setValue(u"shortcuts/capture-screenshot"_s, QString());
    QCOMPARE(app::keysOf(store, u"capture-screenshot"_s), u"F6"_s);
    app::setKeysOf(store, u"capture-screenshot"_s, {}, {});
    QCOMPARE(app::keysOf(store, u"capture.screenshot"_s), QString());
}

void TestShortcuts::doesNotClashWithItself() {
    const core::PaletteStore store(file());
    QVERIFY(!app::shortcutOwner(store, u"Ctrl+Alt+S"_s, u"capture.screenshot"_s));
    QVERIFY(!app::shortcutOwner(store, u"Ctrl+Alt+S"_s, u"capture-screenshot"_s));
    const auto owner = app::shortcutOwner(store, u"Ctrl+Alt+S"_s, u"capture.code"_s);
    QVERIFY(owner);
    QCOMPARE(owner->id, u"capture-screenshot"_s);
}

void TestShortcuts::readyKeysAreFree() {
    QFile catalog(QStringLiteral(DAYLAYER_CATALOG));
    QVERIFY(catalog.open(QIODevice::ReadOnly));
    QHash<QString, QString> owners;
    for (const auto& shortcut : app::preferences::builtInShortcuts()) {
        owners.insert(shortcut.keys, shortcut.id);
    }
    static const QRegularExpression pair(uR"rx(\["([a-z.0-9-]+)", "(Ctrl\+[^"]+)"\])rx"_s);
    int count = 0;
    for (const auto& match : pair.globalMatch(QString::fromUtf8(catalog.readAll()))) {
        const QString command = match.captured(1);
        QCOMPARE(owners.value(match.captured(2), command), command);
        owners.insert(match.captured(2), command);
        ++count;
    }
    QVERIFY(count > 10);
}

QTEST_GUILESS_MAIN(TestShortcuts)
#include "test_shortcuts.moc"
