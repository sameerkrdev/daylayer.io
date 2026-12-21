// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher/clipboard_history.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using daylayer::app::Clip;
using daylayer::app::ClipboardHistory;
using daylayer::app::colourOf;
using daylayer::app::isLink;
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

QByteArray png(QColor color) {
    QImage image(4, 4, QImage::Format_RGB32);
    image.fill(color);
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
        set("clipboardEnabled", true);
        set("paletteClipboard", true);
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
        QCOMPARE(history.clips().size(), 1);
        const QString path = history.clips().first().image;
        QVERIFY(path.startsWith(m_root.filePath(QStringLiteral("XDG_RUNTIME_DIR"))));
        QCOMPARE(QFile::permissions(path) &
                     ~(kPrivateFile | QFileDevice::ReadUser | QFileDevice::WriteUser),
                 QFileDevice::Permissions());
        history.remove(path);
        QVERIFY(!QFile::exists(path));
    }

    void keptAfterARestartWhenAsked() {
        set("clipboardKeep", true);
        QString picture;
        {
            ClipboardHistory history;
            history.addText(QStringLiteral("kept"));
            history.addImage(png(Qt::blue));
            picture = history.clips().first().image;
        }
        QVERIFY(picture.startsWith(m_root.filePath(QStringLiteral("XDG_DATA_HOME"))));
        ClipboardHistory history;
        QCOMPARE(texts(history), QStringList({QStringLiteral("picture"), QStringLiteral("kept")}));

        // Not kept any more: the saved history is gone, the clips go on until Daylayer ends.
        set("clipboardKeep", false);
        history.update();
        QVERIFY(!QFile::exists(picture));
        QVERIFY(!QDir(QFileInfo(picture).path()).exists());
        QVERIFY(QFile::exists(history.clips().first().image));
    }

    void turningItOffForgetsEverything() {
        ClipboardHistory history;
        history.addImage(png(Qt::green));
        const QString path = history.clips().first().image;
        set("paletteClipboard", false);
        history.update();
        QVERIFY(history.clips().isEmpty());
        QVERIFY(!QFile::exists(path));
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
