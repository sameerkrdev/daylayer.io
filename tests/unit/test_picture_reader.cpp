// SPDX-License-Identifier: GPL-3.0-or-later
#include "stub_programs.h"
#include "vision/picture_reader.h"
#include "vision/text_index.h"

#include <QCoreApplication>
#include <QImage>
#include <QSettings>
#include <QStandardPaths>
#include <QTest>

#include <optional>

using daylayer::app::missingReaders;
using daylayer::app::Reading;
using daylayer::app::readPicture;
using daylayer::app::TextIndex;
using namespace Qt::StringLiterals;

namespace {

// Checks that a PNG comes in, and answers with a line per picture.
constexpr const char* kTesseract =
    "if [ \"$1\" = --list-langs ]; then echo 'List (2):'; echo eng; echo osd; exit 0; fi\n"
    "[ \"$(head -c 4 | tail -c 3)\" = PNG ] || exit 1\n"
    "cat > /dev/null\n"
    "echo 'Estimating resolution' >&2\n"
    "[ \"$6\" = 3 ] && [ -e \"$ONLY_BLOCK\" ] && exit 0\n"
    "echo 'Invoice 12  '\n";
constexpr const char* kZbarimg =
    "cat > /dev/null\n"
    "echo \"<barcodes><symbol type='QR-Code'><data><![CDATA[https://daylayer.io]]></data></symbol>"
    "</barcodes>\"\n";

QImage picture() {
    QImage image(40, 20, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    return image;
}

Reading read(const QImage& image) {
    QObject context;
    std::optional<Reading> result;
    readPicture(image, &context, [&result](const Reading& reading) { result = reading; });
    (void)QTest::qWaitFor([&result] { return result.has_value(); });
    Reading never;
    never.problem = u"no answer"_s;
    return result.value_or(never);
}

QString indexFile() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           u"/daylayer/picture-text.json"_s;
}

} // namespace

class TestPictureReader : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(u"daylayer-test-reader"_s);
        QSettings().clear();
        m_programs.only();
    }
    void nothingInstalled() {
        QCOMPARE(missingReaders(), QStringList({u"tesseract"_s, u"zbarimg"_s}));
        const Reading reading = read(picture());
        QVERIFY(reading.isEmpty());
        QVERIFY(reading.problem.isEmpty());
        QCOMPARE(reading.missing.size(), 2);
    }
    void textOnly() {
        const StubPrograms fresh; // Puts the system's tools back on PATH, for the stubs' own use.
        fresh.add(u"tesseract"_s, kTesseract);
        fresh.add(u"zbarimg"_s, "cat > /dev/null; exit 4\n");
        const Reading reading = read(picture());
        QCOMPARE(reading.text, u"Invoice 12"_s);
        QVERIFY(reading.onlyText());
        QVERIFY(reading.problem.isEmpty());

        // A word that is missed on the page is found as one block.
        QFile flag(fresh.path(u"flag"_s));
        QVERIFY(flag.open(QIODevice::WriteOnly));
        qputenv("ONLY_BLOCK", flag.fileName().toUtf8());
        QCOMPARE(read(picture()).text, u"Invoice 12"_s);
        qunsetenv("ONLY_BLOCK");
    }
    void codesToo() {
        const StubPrograms fresh;
        fresh.add(u"tesseract"_s, kTesseract);
        fresh.add(u"zbarimg"_s, kZbarimg);
        const Reading reading = read(picture());
        QCOMPARE(reading.codes.size(), 1);
        QVERIFY(!reading.onlyText()); // A link is shown first.
    }
    void problems() {
        const StubPrograms fresh;
        fresh.add(u"tesseract"_s, "[ \"$1\" = --list-langs ] && echo eng && exit 0\nexit 1\n");
        fresh.add(u"zbarimg"_s, "exit 4\n");
        QVERIFY(!read(picture()).problem.isEmpty());
        QVERIFY(!read(QImage()).problem.isEmpty());
        fresh.add(u"tesseract"_s, "echo osd\n"); // No language at all.
        QVERIFY(!read(picture()).problem.isEmpty());
    }
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void index() {
        const StubPrograms fresh;
        fresh.add(u"tesseract"_s, kTesseract);
        const QString kept = fresh.path(u"shot.png"_s);
        QVERIFY(picture().save(kept));
        const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
        const QString passing = runtime + u"/daylayer-test-reader.png"_s;
        QVERIFY(picture().save(passing));

        TextIndex off;
        off.setPictures({kept});
        QCOMPARE(off.size(), 0);

        QSettings().setValue(u"preferences/readerEnabled"_s, true);
        QSettings().setValue(u"preferences/readerIndex"_s, true);
        TextIndex index;
        index.setPictures({kept, passing});
        QTRY_COMPARE(index.size(), 2);
        QCOMPARE(index.textOf(kept), u"Invoice 12"_s);
        QCOMPARE(index.textOf(passing), u"Invoice 12"_s);
        QCOMPARE(QFile::permissions(indexFile()) &
                     (QFileDevice::ReadGroup | QFileDevice::ReadOther),
                 QFileDevice::Permissions());

        // What is under /run/user is not written down.
        const TextIndex later;
        QCOMPARE(later.size(), 1);
        QCOMPARE(later.textOf(kept), u"Invoice 12"_s);

        index.setPictures({passing}); // The screenshot was deleted.
        QCOMPARE(index.size(), 1);
        index.clear();
        QCOMPARE(index.size(), 0);
        QVERIFY(!QFile::exists(indexFile()));
        QFile::remove(passing);
        QSettings().clear();
    }

private: // NOLINT(readability-redundant-access-specifiers): moc needs it after the slots.
    StubPrograms m_programs;
};

QTEST_GUILESS_MAIN(TestPictureReader)
#include "test_picture_reader.moc"
