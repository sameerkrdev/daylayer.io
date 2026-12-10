// SPDX-License-Identifier: GPL-3.0-or-later
#include "markup_painter.h"

#include <QTest>

using daylayer::app::paintMarks;

namespace {

// The colour at the middle of a white picture with `marks` painted on it.
QColor colourOf(const QVariantList& marks) {
    QImage image(100, 100, QImage::Format_RGB32);
    image.fill(Qt::white);
    QPainter painter(&image);
    paintMarks(painter, marks, image, 1, 1);
    painter.end();
    return image.pixelColor(50, 50);
}

} // namespace

class TestMarkupPainter : public QObject {
    Q_OBJECT

private slots:
    // A later mark covers an earlier one, whichever of the two kinds comes first.
    void laterMarkIsOnTop() {
        const QVariantList points{10, 10, 90, 90};
        const QVariantMap redaction{{"kind", "blur"}, {"style", "redact"}, {"points", points}};
        const QVariantMap box{{"kind", "box"},
                              {"color", "#ff0000"},
                              {"width", 2},
                              {"fill", true},
                              {"points", points}};
        QCOMPARE(colourOf({redaction, box}), QColor(Qt::red));
        QCOMPARE(colourOf({box, redaction}), QColor(Qt::black));
    }
};

QTEST_GUILESS_MAIN(TestMarkupPainter)
#include "test_markup_painter.moc"
