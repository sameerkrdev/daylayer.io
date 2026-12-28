// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/crypto/sealed.h"
#include "launcher/clipboard_history.h"
#include "preferences.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using daylayer::app::agoText;
using daylayer::app::appIgnored;
using daylayer::app::Clip;
using daylayer::app::ClipboardHistory;
using daylayer::app::colourOf;
using daylayer::app::dayGroup;
using daylayer::app::isEmail;
using daylayer::app::isLink;
using daylayer::app::sequenceRestarts;
using daylayer::app::sizeText;
namespace preferences = daylayer::app::preferences;
using namespace Qt::StringLiterals;

namespace {

void set(const char* key, const QVariant& value) {
    QSettings().setValue(QStringLiteral("preferences/") + QLatin1StringView(key), value);
}

QStringList texts(const ClipboardHistory& history) {
    QStringList result;
    for (const Clip& clip : history.clips()) {
        result << (clip.image.isEmpty() ? clip.text : QStringLiteral("picture"));
    }
    return result;
}

QByteArray png(QColor color, const QString& comment = {}) {
    QImage image(4, 4, QImage::Format_RGB32);
    image.fill(color);
    if (!comment.isEmpty()) {
        image.setText(QStringLiteral("Comment"), comment);
    }
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

constexpr auto kPrivateFile = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

} // namespace

class TestClipboardHistory : public QObject {
    Q_OBJECT

    QTemporaryDir m_root;
    const QByteArray m_key = daylayer::core::newSealKey();

private slots:
    void initTestCase() {
        QVERIFY(m_root.isValid());
        // Nothing of the real user's: settings, data and the runtime folder are all in here.
        for (const char* name : {"XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_RUNTIME_DIR"}) {
            const QString path = m_root.filePath(QLatin1StringView(name));
            QVERIFY(QDir().mkpath(path));
            QFile::setPermissions(path, kPrivateFile | QFileDevice::ExeOwner);
            qputenv(name, path.toUtf8());
        }
        QCoreApplication::setOrganizationName(QStringLiteral("daylayer-test"));
        QCoreApplication::setApplicationName(QStringLiteral("daylayer-test"));
    }

    void init() {
        QSettings().clear();
        QDir(m_root.filePath(u"XDG_DATA_HOME/daylayer"_s)).removeRecursively();
        set("clipboardEnabled", true);
    }

    // An update must not start to remember what is copied.
    void joinsTheOldSwitches() {
        QSettings settings;
        preferences::joinClipboardSwitches();
        QVERIFY(!preferences::paletteClipboard()); // Only the feature was on.
        set("clipboardEnabled", true);
        preferences::joinClipboardSwitches();
        QVERIFY(preferences::paletteClipboard()); // Turned on since.
        settings.clear();
        set("clipboardEnabled", true);
        set("paletteClipboard", true);
        preferences::joinClipboardSwitches();
        QVERIFY(preferences::paletteClipboard());
    }

    // Emoji and focus time were part of "everyday".
    void keepsEmojiAndFocusOn() {
        QSettings settings;
        settings.clear();
        set("everydayEnabled", true);
        preferences::splitEveryday();
        QVERIFY(preferences::extensionOn(QStringLiteral("emoji")));
        QVERIFY(preferences::extensionOn(QStringLiteral("focus")));
        set("focusEnabled", false);
        preferences::splitEveryday();
        QVERIFY(!preferences::extensionOn(QStringLiteral("focus"))); // Turned off since.
        settings.clear();
        preferences::splitEveryday();
        QVERIFY(!preferences::extensionOn(QStringLiteral("emoji")));
    }

    // Snippets were part of "emoji", and quick links of "web".
    void keepsSnippetsAndLinksOn() {
        QSettings settings;
        settings.clear();
        set("emojiEnabled", true);
        preferences::splitSnippets();
        QVERIFY(preferences::extensionOn(u"snippets"_s));
        QVERIFY(!preferences::extensionOn(u"links"_s));
        set("snippetsEnabled", false);
        set("webEnabled", true);
        preferences::splitSnippets();
        QVERIFY(!preferences::extensionOn(u"snippets"_s)); // Turned off since.
        QVERIFY(!preferences::extensionOn(u"links"_s));    // Asked once only.
    }

    static void startsPastingAtTheNewestAgain() {
        const QDateTime now = QDateTime::currentDateTime();
        const QDateTime before = now.addSecs(-10);
        QVERIFY(sequenceRestarts({}, before, now, 60)); // The first time.
        QVERIFY(!sequenceRestarts(before, now.addSecs(-20), now, 60));
        QVERIFY(sequenceRestarts(before, now.addSecs(-5), now, 60)); // Copied since.
        QVERIFY(sequenceRestarts(now.addSecs(-61), now.addSecs(-90), now, 60));
    }

    void countsHowOftenATextWasCopied() {
        ClipboardHistory history;
        for (const QString& text : {u"one"_s, u"one"_s, u"two"_s, u"one"_s}) {
            history.addText(text);
        }
        QCOMPARE(history.clips().constFirst().text, u"one"_s);
        QCOMPARE(history.clips().constFirst().times, 2); // Twice in a row counts once.
        QVERIFY(history.clips().constFirst().first.isValid());
    }

    void keepsNewestFirstWithoutDuplicates() {
        ClipboardHistory history;
        history.addText(QStringLiteral("one"));
        history.addText(QStringLiteral("two"));
        history.addText(QStringLiteral("one"));
        history.addText(QStringLiteral("   "));
        QCOMPARE(texts(history), QStringList({QStringLiteral("one"), QStringLiteral("two")}));
    }

    void pinnedClipsStayOnTopAndPastTheLimit() {
        set("clipboardMost", 2);
        ClipboardHistory history;
        history.addText(QStringLiteral("pinned"));
        history.setPinned(QStringLiteral("pinned"), true);
        for (const char* text : {"a", "b", "c"}) {
            history.addText(QString::fromLatin1(text));
        }
        QCOMPARE(texts(history),
                 QStringList({QStringLiteral("pinned"), QStringLiteral("c"), QStringLiteral("b")}));
        history.clear();
        QCOMPARE(texts(history), QStringList({QStringLiteral("pinned")}));
    }

    void pausedTakesNothing() {
        ClipboardHistory history;
        history.setPaused(true);
        history.addText(QStringLiteral("secret"));
        QVERIFY(history.clips().isEmpty());
    }

    void picturesAreFilesOnlyTheUserReads() {
        ClipboardHistory history;
        history.addImage(png(Qt::red));
        history.addImage(png(Qt::red)); // The same picture again.
        history.addImage(png(Qt::red, QStringLiteral("another file")));
        QCOMPARE(history.clips().size(), 1);
        const QString path = history.clips().first().image;
        QVERIFY(path.startsWith(m_root.filePath(QStringLiteral("XDG_RUNTIME_DIR"))));
        QCOMPARE(QFile::permissions(path) &
                     ~(kPrivateFile | QFileDevice::ReadUser | QFileDevice::WriteUser),
                 QFileDevice::Permissions());
        history.remove(path);
        QVERIFY(!QFile::exists(path));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void keptAfterARestartWhenAsked() {
        set("clipboardKeep", true);
        {
            ClipboardHistory history;
            history.addText(u"before the key"_s);
            QVERIFY(history.needsKey());
            QVERIFY(!ClipboardHistory::hasVault()); // Nothing is written without it.
            QCOMPARE(history.openVault(m_key), ClipboardHistory::Opened::Yes);
            history.addText(u"kept-text"_s);
            history.addImage(png(Qt::blue));
            QVERIFY(history.isSaved());
        }
        // Nothing of it can be read in the folder, names included.
        const QDir vault(m_root.filePath(u"XDG_DATA_HOME/daylayer/clipboard"_s));
        QCOMPARE(vault.entryList(QDir::Files).size(), 2);
        for (const QFileInfo& info : vault.entryInfoList(QDir::Files)) {
            QVERIFY(info.fileName().endsWith(u".sealed"_s));
            QFile file(info.filePath());
            QVERIFY(file.open(QIODevice::ReadOnly));
            const QByteArray bytes = file.readAll();
            QVERIFY(!bytes.contains("kept-text"));
            QVERIFY(!bytes.contains("PNG"));
        }

        ClipboardHistory history;
        QVERIFY(history.clips().isEmpty());
        history.addText(u"copied meanwhile"_s);
        QCOMPARE(history.openVault(m_key), ClipboardHistory::Opened::Yes);
        QCOMPARE(texts(history), QStringList({u"copied meanwhile"_s, u"picture"_s, u"kept-text"_s,
                                              u"before the key"_s}));
        const QString picture = history.clips().at(1).image;
        QVERIFY(picture.startsWith(m_root.filePath(u"XDG_RUNTIME_DIR"_s)));
        history.remove(picture);
        QCOMPARE(vault.entryList(QDir::Files).size(), 1);

        // Not kept any more: the saved history is gone, the clips go on until Daylayer ends.
        set("clipboardKeep", false);
        history.update();
        QVERIFY(!vault.exists());
        QCOMPARE(history.clips().size(), 3);
    }

    void anotherKeyChangesNothing() {
        set("clipboardKeep", true);
        {
            ClipboardHistory history;
            QCOMPARE(history.openVault(m_key), ClipboardHistory::Opened::Yes);
            history.addText(u"kept"_s);
        }
        {
            ClipboardHistory history;
            QCOMPARE(history.openVault(daylayer::core::newSealKey()),
                     ClipboardHistory::Opened::Unreadable);
            history.addText(u"in memory"_s);
            QVERIFY(history.needsKey());
        }
        ClipboardHistory history;
        QCOMPARE(history.openVault(m_key), ClipboardHistory::Opened::Yes);
        QCOMPARE(texts(history), QStringList({u"kept"_s}));
        const QString aside = ClipboardHistory::putVaultAside();
        QVERIFY(QFile::exists(aside + u"/history.sealed"_s));
        QVERIFY(!ClipboardHistory::hasVault());
        QVERIFY(QDir(aside).removeRecursively());
    }

    void encryptsAnOlderHistory() {
        set("clipboardKeep", true);
        set("clipboardDays", 0);
        const QDir vault(m_root.filePath(u"XDG_DATA_HOME/daylayer/clipboard"_s));
        QDir(vault).removeRecursively();
        QVERIFY(QDir().mkpath(vault.path()));
        const auto write = [&vault](const QString& name, const QByteArray& bytes) {
            QFile file(vault.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(bytes), bytes.size());
        };
        write(u"a.png"_s, png(Qt::cyan));
        write(u"history.json"_s, "not JSON");
        {
            ClipboardHistory history;
            QCOMPARE(history.openVault(m_key), ClipboardHistory::Opened::PlainLeft);
            QVERIFY(QFile::exists(vault.filePath(u"a.png"_s))); // Left as it was.
        }
        write(u"history.json"_s, "[{\"copied\": \"2026-12-01T10:00:00\", \"image\": \"a.png\"},"
                                 " {\"copied\": \"2026-12-01T09:00:00\", \"text\": \"old\"}]");
        ClipboardHistory history;
        QCOMPARE(history.openVault(m_key), ClipboardHistory::Opened::Yes);
        QCOMPARE(texts(history), QStringList({u"picture"_s, u"old"_s}));
        QVERIFY(QFile::exists(history.clips().first().image));
        QVERIFY(vault.entryList({u"*.png"_s, u"*.json"_s}, QDir::Files).isEmpty());
        QCOMPARE(vault.entryList({u"*.sealed"_s}, QDir::Files).size(), 2);
    }

    void forgetsEverything() {
        ClipboardHistory history;
        history.addImage(png(Qt::green));
        const QString path = history.clips().first().image;
        history.setPinned(path, true);
        history.forgetAll();
        QVERIFY(history.clips().isEmpty());
        QVERIFY(!QFile::exists(path));
    }

    void turningTheFeatureOffKeepsEverything() {
        set("clipboardKeep", true);
        ClipboardHistory history;
        QCOMPARE(history.openVault(m_key), ClipboardHistory::Opened::Yes);
        history.addText(u"mine"_s);
        set("clipboardEnabled", false);
        history.update();
        QVERIFY(ClipboardHistory::hasVault());
        set("clipboardEnabled", true);
        history.update();
        QCOMPARE(texts(history), QStringList({u"mine"_s}));
    }

    void clearsWhatIsStillLocked() {
        set("clipboardKeep", true);
        {
            ClipboardHistory history;
            QCOMPARE(history.openVault(m_key), ClipboardHistory::Opened::Yes);
            history.addText(u"private"_s);
            history.addText(u"pinned"_s);
            history.setPinned(u"pinned"_s, true);
        }
        ClipboardHistory history;
        history.clear();
        history.addText(u"later"_s);
        QCOMPARE(history.openVault(m_key), ClipboardHistory::Opened::Yes);
        QCOMPARE(texts(history), QStringList({u"pinned"_s, u"later"_s}));
    }

    void keepsFilesNamesAndSourcesAfterARestart() {
        set("clipboardKeep", true);
        {
            ClipboardHistory history;
            QCOMPARE(history.openVault(m_key), ClipboardHistory::Opened::Yes);
            history.addFiles({u"/tmp/a.txt"_s, u"/tmp/b.txt"_s}, u"Files"_s);
            history.addText(u"secret"_s);
            history.setTitle(u"secret"_s, u"  My note "_s);
            history.addText(u"secret"_s); // Copied again: the name stays.
        }
        ClipboardHistory history;
        QCOMPARE(history.openVault(m_key), ClipboardHistory::Opened::Yes);
        const QList<Clip> clips = history.clips();
        QCOMPARE(clips.size(), 2);
        QCOMPARE(clips.at(0).title, u"My note"_s);
        QVERIFY(clips.at(1).files);
        QCOMPARE(clips.at(1).text, u"/tmp/a.txt\n/tmp/b.txt"_s);
        QCOMPARE(clips.at(1).source, u"Files"_s);
    }

    void removesRecentClipsButPinned() {
        ClipboardHistory history;
        history.addText(u"old"_s);
        history.addText(u"pinned"_s);
        history.setPinned(u"pinned"_s, true);
        history.addText(u"new"_s);
        history.removeSince(QDateTime::currentDateTime().addSecs(1)); // Nothing that new.
        QCOMPARE(texts(history).size(), 3);
        history.removeSince(QDateTime::currentDateTime().addSecs(-60));
        QCOMPARE(texts(history), QStringList({u"pinned"_s}));
    }

    static void tellsHowLongAgo() {
        const QDateTime now(QDate(2026, 12, 22), QTime(15, 0));
        QCOMPARE(agoText(now.addSecs(-20), now), u"Just now"_s);
        QCOMPARE(agoText(now.addSecs(-300), now), u"5 min ago"_s);
        QCOMPARE(agoText(now.addSecs(-10'859), now), u"3 h ago"_s);
        QCOMPARE(agoText(now.addSecs(-57'600), now), u"Yesterday"_s);
        QCOMPARE(agoText(now.addDays(-4), now), u"4 days ago"_s);
        QVERIFY(!agoText(now.addDays(-30), now).contains(u"ago"_s));
        // By the calendar's days, not by 24 hours.
        QCOMPARE(dayGroup(now.addSecs(-3600), now), u"Today"_s);
        QCOMPARE(dayGroup(now.addSecs(-57'600), now), u"Yesterday"_s);
        QCOMPARE(dayGroup(now.addDays(-7), now), u"Last 7 days"_s);
        QCOMPARE(dayGroup(now.addDays(-8), now), u"Last 30 days"_s);
        QCOMPARE(dayGroup(now.addDays(-31), now), u"Older"_s);
    }

    void tellsTheSize() {
        QCOMPARE(sizeText({.text = u"héllo"_s, .image = {}, .copied = {}}), u"5 characters"_s);
        QCOMPARE(sizeText({.text = u"/a\n/b\n/c"_s, .image = {}, .copied = {}, .files = true}),
                 u"3 files"_s);
        QCOMPARE(sizeText({.text = u"/a"_s, .image = {}, .copied = {}, .files = true}),
                 u"1 file"_s);
        ClipboardHistory history;
        history.addImage(png(Qt::yellow));
        QVERIFY(sizeText(history.clips().first()).startsWith(u"4 × 4, "_s));
    }

    void keepsFormatting() {
        ClipboardHistory history;
        history.addText(u"bold"_s, {}, u"<b>bold</b>"_s, u"{\\rtf1 bold}"_s);
        history.addText(u"other"_s);
        QCOMPARE(history.clips().last().html, u"<b>bold</b>"_s);
        QCOMPARE(history.clips().last().rtf, u"{\\rtf1 bold}"_s);
        history.addText(u"bold"_s); // Copied again as plain text.
        QCOMPARE(history.clips().first().html, u"<b>bold</b>"_s);
        history.moveToTop(u"other"_s);
        QCOMPARE(history.clips().first().text, u"other"_s);
        QCOMPARE(history.clips().size(), 2);
    }

    static void tellsEmailsApart() {
        QVERIFY(isEmail(u" name.x+y@example.co.uk "_s));
        for (const QString& text :
             {u"a@b"_s, u"mail me: a@example.com"_s, u"@example.com"_s, QString()}) {
            QVERIFY2(!isEmail(text), qPrintable(text));
        }
    }

    static void leavesOutChosenApps() {
        const QString list = u"KeePassXC\n  org.gnome.Terminal \n\n"_s;
        QVERIFY(appIgnored(u"keepassxc"_s, u"org.keepassxc.KeePassXC.desktop"_s, list));
        QVERIFY(appIgnored(u"Terminal"_s, u"org.gnome.Terminal.desktop"_s, list));
        QVERIFY(!appIgnored(u"Firefox"_s, u"firefox.desktop"_s, list));
        QVERIFY(!appIgnored({}, {}, list)); // Not known: kept.
        QVERIFY(!appIgnored(u"Firefox"_s, {}, QString()));
    }

    static void tellsColoursApart() {
        QCOMPARE(colourOf(u"#f80"_s), u"#ffff8800"_s);
        QCOMPARE(colourOf(u" #FF8800 "_s), u"#ffff8800"_s);
        QCOMPARE(colourOf(u"#ff880080"_s), u"#80ff8800"_s); // CSS puts the alpha last.
        QCOMPARE(colourOf(u"rgb(255, 136, 0)"_s), u"#ffff8800"_s);
        QCOMPARE(colourOf(u"rgba(255,136,0,0.5)"_s), u"#ffff8800"_s);
        QCOMPARE(colourOf(u"hsl(0, 100%, 50%)"_s), u"#ffff0000"_s);
    }

    static void leavesOtherTextsAlone() {
        for (const QString& text : {u"#f8"_s, u"#ggg"_s, u"rgb(256, 0, 0)"_s, u"red"_s,
                                    u"hsl(400, 10%, 10%)"_s, u"color: #fff"_s, QString()}) {
            QVERIFY2(colourOf(text).isEmpty(), qPrintable(text));
        }
    }

    static void tellsLinksApart() {
        QVERIFY(isLink(u"https://daylayer.io/docs?a=1"_s));
        QVERIFY(isLink(u" http://localhost:3000 "_s));
        for (const QString& text : {u"see https://daylayer.io"_s, u"daylayer.io"_s,
                                    u"file:///etc/passwd"_s, u"https://"_s, QString()}) {
            QVERIFY2(!isLink(text), qPrintable(text));
        }
    }
};

QTEST_GUILESS_MAIN(TestClipboardHistory)
#include "test_clipboard_history.moc"
