// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/pictures.h"

#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using daylayer::app::savePicture;

// The converter for pictures. AVIF, JPEG XL and GIF need FFmpeg.
class TestPictures : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void converts_data();
    void converts();
    void changes();
    void fitsIntoASize();
    void saysWhatIsWrong();

private: // NOLINT(readability-redundant-access-specifiers)
    [[nodiscard]] QString at(const QString& name) const { return m_folder.filePath(name); }

    QTemporaryDir m_folder;
};

void TestPictures::initTestCase() {
    // Left half red, right half see-through; an odd size.
    QImage image(301, 201, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    QPainter(&image).fillRect(0, 0, 150, 201, Qt::red);
    QVERIFY(image.save(at(u"in.png"_s)));
    // Nothing that compresses well.
    QImage noise(400, 400, QImage::Format_RGB32);
    quint32 number = 1;
    for (int y = 0; y < noise.height(); ++y) {
        for (int x = 0; x < noise.width(); ++x) {
            number = (number * 1664525) + 1013904223;
            noise.setPixel(x, y, number >> 8);
        }
    }
    QVERIFY(noise.save(at(u"noise.png"_s)));
}

void TestPictures::converts_data() {
    QTest::addColumn<QString>("format");
    QTest::addColumn<bool>("seeThrough");
    QTest::newRow("png") << u"png"_s << true;
    QTest::newRow("jpg") << u"jpg"_s << false;
    QTest::newRow("webp") << u"webp"_s << true;
    QTest::newRow("avif") << u"avif"_s << true;
    QTest::newRow("jxl") << u"jxl"_s << true;
    QTest::newRow("tiff") << u"tiff"_s << true;
    QTest::newRow("bmp") << u"bmp"_s << false;
    QTest::newRow("gif") << u"gif"_s << true;
}

void TestPictures::converts() {
    QFETCH(const QString, format);
    QFETCH(const bool, seeThrough);
    const QString made = at(u"made."_s + format);
    QCOMPARE(savePicture(at(u"in.png"_s), {}, made), QString());
    // And back, as the converter reads every kind it writes.
    const QString back = at(format + u"-back.png"_s);
    QCOMPARE(savePicture(made, {}, back), QString());
    const QImage image(back);
    QCOMPARE(image.size(), QSize(301, 201));
    const QColor left = image.pixelColor(50, 100);
    QVERIFY2(left.red() > 240 && left.green() < 15 && left.blue() < 15, qPrintable(left.name()));
    const QColor right = image.pixelColor(250, 100);
    if (seeThrough) {
        QVERIFY(right.alpha() < 5);
    } else {
        QVERIFY(right.red() > 240 && right.green() > 240 && right.alpha() == 255);
    }
}

void TestPictures::changes() {
    QCOMPARE(savePicture(at(u"in.png"_s),
                         {{u"longest"_s, u"100"_s}, {u"turn"_s, u"90"_s}, {u"grey"_s, true}},
                         at(u"turned.png"_s)),
             QString());
    const QImage turned(at(u"turned.png"_s));
    QCOMPARE(turned.size(), QSize(66, 100));
    const QColor top = turned.pixelColor(30, 20);
    QCOMPARE(top.red(), top.green());
    QCOMPARE(top.alpha(), 255);
    QCOMPARE(turned.pixelColor(30, 90).alpha(), 0);

    QCOMPARE(savePicture(at(u"in.png"_s), {{u"mirror"_s, true}, {u"behind"_s, u"black"_s}},
                         at(u"mirrored.png"_s)),
             QString());
    const QImage mirrored(at(u"mirrored.png"_s));
    QCOMPARE(mirrored.pixelColor(50, 100), QColor(Qt::black));
    QCOMPARE(mirrored.pixelColor(250, 100), QColor(Qt::red));

    QCOMPARE(savePicture(at(u"noise.png"_s), {}, at(u"icon.ico"_s)), QString());
    QCOMPARE(QImage(at(u"icon.ico"_s)).size(), QSize(256, 256));
}

void TestPictures::fitsIntoASize() {
    for (const QString& format : {u"jpg"_s, u"png"_s}) {
        const QString made = at(u"small."_s + format);
        QCOMPARE(savePicture(at(u"noise.png"_s), {{u"kilobytes"_s, u"40"_s}}, made), QString());
        QVERIFY(QFileInfo(made).size() <= 40'000);
        QVERIFY(QFileInfo(made).size() > 15'000); // Not much worse than it has to be.
    }
}

void TestPictures::saysWhatIsWrong() {
    QVERIFY(!savePicture(at(u"none.png"_s), {}, at(u"x.png"_s)).isEmpty());
    QVERIFY(!savePicture(at(u"in.png"_s), {}, at(u"x.odd"_s)).isEmpty());
    QVERIFY(!savePicture(at(u"noise.png"_s), {}, at(u"in.png"_s)).isEmpty()); // It is there.
    QCOMPARE(QImage(at(u"in.png"_s)).size(), QSize(301, 201));
}

QTEST_GUILESS_MAIN(TestPictures)
#include "test_pictures.moc"
