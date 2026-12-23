// SPDX-License-Identifier: GPL-3.0-or-later
#include "picture_edit.h"

#include <QPainter>
#include <QTest>

using namespace Qt::StringLiterals;
using daylayer::app::adjusted;
using daylayer::app::edited;

namespace {

// Red and green above blue and white, 200 × 100.
QImage four() {
    QImage image(200, 100, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::red);
    QPainter painter(&image);
    painter.fillRect(100, 0, 100, 50, Qt::green);
    painter.fillRect(0, 50, 100, 50, Qt::blue);
    painter.fillRect(100, 50, 100, 50, Qt::white);
    return image;
}

QImage plain(const QColor& color) {
    QImage image(300, 200, QImage::Format_ARGB32_Premultiplied);
    image.fill(color);
    return image;
}

bool close(const QColor& one, const QColor& other, int most = 3) {
    return std::abs(one.red() - other.red()) <= most &&
           std::abs(one.green() - other.green()) <= most &&
           std::abs(one.blue() - other.blue()) <= most;
}

} // namespace

class TestPictureEdit : public QObject {
    Q_OBJECT

private slots:
    void leavesAlone() {
        QCOMPARE(adjusted(four(), {}), four());
        QCOMPARE(adjusted(four(), {{u"contrast"_s, 0}, {u"odd"_s, 0}}), four());
        QVERIFY(adjusted({}, {{u"contrast"_s, 1}}).isNull());
        // The matrix for no change of colour, when only something else changes.
        const QColor color(200, 100, 50);
        QVERIFY(
            close(adjusted(plain(color), {{u"vignette"_s, 0.001}}).pixelColor(150, 100), color));
    }

    void adjusts() {
        const auto seen = [](const QColor& color, const QVariantMap& values) {
            return adjusted(plain(color), values).pixelColor(150, 100);
        };
        const QColor grey(100, 100, 100);
        QVERIFY(seen(grey, {{u"brightness"_s, 0.5}}).red() > 150);
        QVERIFY(seen(grey, {{u"contrast"_s, 1}}).red() < 70);
        QVERIFY(seen(grey, {{u"shadows"_s, 1}}).red() > 130);
        QVERIFY(seen(QColor(230, 230, 230), {{u"highlights"_s, -1}}).red() < 185);
        QCOMPARE(seen(QColor(0, 0, 0), {{u"shadows"_s, 1}}).red(), 0); // Black stays black.
        QCOMPARE(seen(grey, {{u"black"_s, 0.5}}).red(), 0);
        QCOMPARE(seen(QColor(130, 130, 130), {{u"white"_s, -0.5}}).red(), 255);
        QVERIFY(seen(grey, {{u"middle"_s, 0.5}}).red() > 130);
        const QColor warm = seen(grey, {{u"temperature"_s, 1}});
        QVERIFY(warm.red() > 115 && warm.blue() < 85);
        const QColor none = seen(QColor(200, 100, 50), {{u"saturation"_s, -1}});
        QVERIFY(std::abs(none.red() - none.blue()) < 3 && std::abs(none.red() - none.green()) < 3);
        // A third around turns red towards green, and all the way is where it was.
        const QColor turned = seen(QColor(200, 40, 40), {{u"hue"_s, 120}});
        QVERIFY(turned.green() > turned.red() && turned.green() > turned.blue());
        QVERIFY(close(seen(QColor(200, 100, 50), {{u"hue"_s, 180}, {u"brightness"_s, 0}}),
                      seen(QColor(200, 100, 50), {{u"hue"_s, -180}})));
    }

    void changesDetail() {
        const QImage soft = adjusted(four(), {{u"blur"_s, 1}});
        const QColor edge = soft.pixelColor(100, 25);
        QVERIFY(edge.red() > 60 && edge.red() < 200 && edge.green() > 60 && edge.green() < 200);
        QVERIFY(close(soft.pixelColor(20, 20), Qt::red));
        // What is see-through gives nothing to what is beside it.
        QImage half = plain(Qt::transparent);
        QPainter(&half).fillRect(0, 0, 150, 200, Qt::red);
        const QColor side = adjusted(half, {{u"blur"_s, 1}}).pixelColor(151, 100);
        QVERIFY(side.red() > 245 && side.alpha() < 200);

        QImage step = plain(QColor(100, 100, 100));
        QPainter(&step).fillRect(150, 0, 150, 200, QColor(150, 150, 150));
        const QImage sharp = adjusted(step, {{u"sharpen"_s, 1}});
        QVERIFY(sharp.pixelColor(149, 100).red() < 95 && sharp.pixelColor(150, 100).red() > 155);
        QCOMPARE(sharp.pixelColor(20, 100).red(), 100);

        const QImage dark = adjusted(plain(Qt::white), {{u"vignette"_s, 1}});
        QVERIFY(dark.pixelColor(0, 0).red() < 20 && dark.pixelColor(150, 100).red() == 255);
    }

    void shapes() {
        const QImage crop =
            edited(four(), u"crop"_s,
                   {{u"x"_s, 110}, {u"y"_s, -20}, {u"width"_s, 500}, {u"height"_s, 60}});
        QCOMPARE(crop.size(), QSize(90, 40)); // Only what is in the picture.
        QCOMPARE(crop.pixelColor(5, 5), QColor(Qt::green));
        QVERIFY(
            edited(four(), u"crop"_s, {{u"x"_s, 300}, {u"width"_s, 9}, {u"height"_s, 9}}).isNull());
        const QImage turned = edited(four(), u"turn"_s, {{u"degrees"_s, 90}});
        QCOMPARE(turned.size(), QSize(100, 200));
        QCOMPARE(turned.pixelColor(10, 10), QColor(Qt::blue));
        QCOMPARE(edited(four(), u"mirror"_s, {}).pixelColor(10, 10), QColor(Qt::green));
        QCOMPARE(edited(four(), u"flip"_s, {}).pixelColor(10, 10), QColor(Qt::blue));
        QCOMPARE(edited(four(), u"resize"_s, {{u"width"_s, 50}, {u"height"_s, 60}}).size(),
                 QSize(50, 60));
        QVERIFY(edited(four(), u"resize"_s, {{u"width"_s, 0}, {u"height"_s, 60}}).isNull());
        QVERIFY(edited(four(), u"resize"_s, {{u"width"_s, 16000}, {u"height"_s, 16000}}).isNull());
        QVERIFY(edited(four(), u"odd"_s, {}).isNull());
        // No empty corners, whatever the shape and the angle.
        for (const QSize& size : {QSize(300, 200), QSize(200, 300), QSize(400, 40)}) {
            for (const double degrees : {-45.0, -3.0, 0.5, 10.0, 30.0}) {
                QImage image(size, QImage::Format_ARGB32_Premultiplied);
                image.fill(Qt::red);
                const QImage straight = edited(image, u"straighten"_s, {{u"degrees"_s, degrees}});
                for (const QPoint& corner :
                     {straight.rect().topLeft(), straight.rect().topRight(),
                      straight.rect().bottomLeft(), straight.rect().bottomRight()}) {
                    QVERIFY2(
                        straight.pixelColor(corner).alpha() > 240,
                        qPrintable(
                            u"%1 × %2 by %3"_s.arg(size.width()).arg(size.height()).arg(degrees)));
                }
            }
        }
    }

    void clearsAColor() {
        QImage image = plain(QColor(250, 250, 250));
        QPainter painter(&image);
        painter.fillRect(100, 50, 100, 100, Qt::red);
        painter.fillRect(130, 80, 20, 20, Qt::white); // White inside the red.
        painter.end();
        const QVariantMap corner{{u"x"_s, 0}, {u"y"_s, 0}, {u"tolerance"_s, 0.1}};
        const QImage around = edited(image, u"clear"_s, corner);
        QCOMPARE(around.pixelColor(290, 190).alpha(), 0);
        QCOMPARE(around.pixelColor(110, 60), QColor(Qt::red));
        QCOMPARE(around.pixelColor(140, 90), QColor(Qt::white));
        QVariantMap all = corner;
        all.insert(u"everywhere"_s, true);
        QCOMPARE(edited(image, u"clear"_s, all).pixelColor(140, 90).alpha(), 0);
        QVERIFY(edited(image, u"clear"_s, {{u"x"_s, 900}}).isNull());
    }

    void covers() {
        QImage image = plain(QColor(40, 90, 160));
        QPainter(&image).fillRect(100, 50, 30, 20, Qt::red);
        const QVariantMap area{{u"x"_s, 95}, {u"y"_s, 45}, {u"width"_s, 40}, {u"height"_s, 30}};
        QCOMPARE(edited(image, u"cover"_s, area), plain(QColor(40, 90, 160)));
        QVERIFY(edited(image, u"cover"_s, {{u"width"_s, 999}, {u"height"_s, 999}}).isNull());
    }
};

QTEST_GUILESS_MAIN(TestPictureEdit)
#include "test_picture_edit.moc"
