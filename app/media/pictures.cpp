// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/pictures.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QProcess>
#include <QTemporaryDir>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

QString tr(const char* text) {
    return QCoreApplication::translate("Media", text);
}

// Runs FFmpeg on `input` and gives the file it makes, which ends in `ending`; empty if it cannot.
// Not for the main thread.
QByteArray throughFfmpeg(const QStringList& arguments, const QString& ending,
                         const QByteArray& input = {}) {
    // A file, as AVIF cannot be written to a pipe.
    const QTemporaryDir folder;
    const QString made = folder.filePath(u"made."_s + ending);
    QProcess process;
    process.start(u"ffmpeg"_s, QStringList{u"-hide_banner"_s, u"-loglevel"_s, u"error"_s} +
                                   arguments + QStringList{made});
    process.write(input);
    process.closeWriteChannel();
    constexpr int kPatienceMs = 60000;
    if (!process.waitForFinished(kPatienceMs) || process.exitStatus() != QProcess::NormalExit ||
        process.exitCode() != 0) {
        return {};
    }
    QFile file(made);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QImage readPicture(const QString& path) {
    QImageReader reader(path);
    reader.setAutoTransform(true); // As the camera was held.
    QImage image = reader.read();
    if (!image.isNull()) {
        return image;
    }
    // HEIC, AVIF and JPEG XL, which Qt does not read here.
    const QStringList from{u"-nostdin"_s, u"-i"_s, u"file:"_s + path};
    const QStringList one{u"-frames:v"_s, u"1"_s};
    QByteArray png;
    if (path.endsWith(u".avif", Qt::CaseInsensitive)) { // What is see-through is a second picture.
        png = throughFfmpeg(
            from + QStringList{u"-filter_complex"_s, u"[0:v:0][0:v:1]alphamerge"_s} + one,
            u"png"_s);
    }
    return QImage::fromData(png.isEmpty() ? throughFfmpeg(from + one, u"png"_s) : png, "PNG");
}

// How FFmpeg makes a picture of the kind `format` from a PNG.
QStringList encoderArguments(const QString& format, int quality, bool seeThrough) {
    if (format == u"gif") {
        return {u"-filter_complex"_s, u"split[a][b];[a]palettegen[p];[b][p]paletteuse"_s};
    }
    // Both count the other way from Qt: 0 is the best.
    if (format == u"jxl") {
        return {u"-c:v"_s, u"libjxl"_s, u"-distance"_s, QString::number((100 - quality) / 10.0)};
    }
    const QString colours = u"scale=out_color_matrix=bt709:out_range=pc,format=yuv444p"_s;
    const QStringList pictures = seeThrough
                                     ? QStringList{u"-filter_complex"_s,
                                                   u"[0:v]split[c][t];[c]"_s + colours +
                                                       u"[v];[t]alphaextract,format=gray,"
                                                       "setparams=colorspace=bt709:range=pc[a]"_s,
                                                   u"-map"_s,
                                                   u"[v]"_s,
                                                   u"-map"_s,
                                                   u"[a]"_s}
                                     : QStringList{u"-vf"_s, colours};
    return pictures + QStringList{u"-c:v"_s,           u"libaom-av1"_s,
                                  u"-still-picture"_s, u"1"_s,
                                  u"-cpu-used"_s,      u"6"_s,
                                  u"-crf"_s,           QString::number((100 - quality) * 63 / 100)};
}

// The picture as a file of the kind `format`; empty if this computer cannot make one.
QByteArray encoded(const QImage& image, const QString& format, int quality) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    if (format == u"avif" || format == u"jxl" || format == u"gif") {
        image.save(&buffer, "PNG");
        return throughFfmpeg(
            QStringList{u"-f"_s, u"image2pipe"_s, u"-c:v"_s, u"png"_s, u"-i"_s, u"pipe:0"_s} +
                encoderArguments(format, quality, image.hasAlphaChannel()),
            format, bytes);
    }
    QImageWriter writer(&buffer, format.toLatin1());
    writer.setQuality(quality);
    if (format == u"tiff") {
        writer.setCompression(1); // LZW, without loss.
    }
    return writer.write(image) ? bytes : QByteArray();
}

} // namespace

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one change after the other.
QString savePicture(const QString& path, const QVariantMap& options, const QString& target) {
    QImage image = readPicture(path);
    if (image.isNull()) {
        return tr("Could not read the picture.");
    }
    const QString format = QFileInfo(target).suffix();
    int longest = options.value(u"longest"_s).toInt();
    if (constexpr int kIcon = 256; format == u"ico" && (longest <= 0 || longest > kIcon)) {
        longest = kIcon; // An icon cannot be larger.
    }
    if (longest > 0 && std::max(image.width(), image.height()) > longest) {
        image = image.scaled(longest, longest, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (const int turn = options.value(u"turn"_s).toInt(); turn != 0) {
        image = image.transformed(QTransform().rotate(turn));
    }
    if (options.value(u"mirror"_s).toBool()) {
        image = image.flipped(Qt::Horizontal);
    }
    if (options.value(u"grey"_s).toBool()) {
        const QImage alpha =
            image.hasAlphaChannel() ? image.convertToFormat(QImage::Format_Alpha8) : QImage();
        image = image.convertToFormat(QImage::Format_Grayscale8)
                    .convertToFormat(alpha.isNull() ? QImage::Format_RGB32 : QImage::Format_ARGB32);
        if (!alpha.isNull()) {
            image.setAlphaChannel(alpha);
        }
    }
    const QString behind = options.value(u"behind"_s).toString();
    // JPEG and BMP have no see-through.
    if (image.hasAlphaChannel() &&
        (format == u"jpg" || format == u"bmp" || behind == u"white" || behind == u"black")) {
        QImage flat(image.size(), QImage::Format_RGB32);
        flat.fill(behind == u"black" ? Qt::black : Qt::white);
        QPainter(&flat).drawImage(0, 0, image);
        image = flat;
    }
    // A new picture: where it was taken and with what camera does not go along.
    const auto clean = [&image] {
        for (const QString& key : image.textKeys()) {
            image.setText(key, {});
        }
    };
    clean();
    const int quality = std::clamp(options.value(u"quality"_s, 85).toInt(), 1, 100);
    QByteArray bytes = encoded(image, format, quality);
    const double most = options.value(u"kilobytes"_s).toString().trimmed().toDouble() * 1000;
    if (most > 0 && !bytes.isEmpty()) {
        static const QStringList lossy{u"jpg"_s, u"webp"_s, u"avif"_s, u"jxl"_s};
        // The best quality that fits; then smaller and smaller.
        while (static_cast<double>(bytes.size()) > most) {
            if (lossy.contains(format)) {
                constexpr int kWorst = 25;
                int low = kWorst;
                int high = quality;
                bytes = encoded(image, format, low);
                while (static_cast<double>(bytes.size()) <= most && high - low > 3) {
                    const int middle = (low + high) / 2;
                    const QByteArray tried = encoded(image, format, middle);
                    if (static_cast<double>(tried.size()) <= most) {
                        low = middle;
                        bytes = tried;
                    } else {
                        high = middle;
                    }
                }
                if (static_cast<double>(bytes.size()) <= most) {
                    break;
                }
            }
            constexpr int kSmallest = 16;
            if (std::min(image.width(), image.height()) <= kSmallest) {
                return tr("It cannot be made that small.");
            }
            image = image.scaled(image.size() * 0.8, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            bytes = encoded(image, format, quality);
        }
    }
    if (bytes.isEmpty()) {
        return tr("This computer cannot make a picture of this kind.");
    }
    QFile file(target);
    return file.open(QIODevice::NewOnly) && file.write(bytes) == bytes.size() ? QString()
                                                                              : file.errorString();
}

QString savePdf(const QStringList& paths, const QString& target) {
    constexpr int kDpi = 150;
    constexpr double kPoints = 72.0 / kDpi;
    QPdfWriter pdf(target);
    pdf.setResolution(kDpi);
    pdf.setPageMargins({});
    QPainter painter;
    for (const QString& path : paths) {
        const QImage image = readPicture(path);
        if (image.isNull()) {
            return tr("Could not read %1.").arg(QFileInfo(path).fileName());
        }
        pdf.setPageSize(
            QPageSize(QSizeF(image.size()) * kPoints, QPageSize::Point, {}, QPageSize::ExactMatch));
        if (!painter.isActive()) {
            if (!painter.begin(&pdf)) {
                return tr("Could not write %1.").arg(target);
            }
        } else {
            pdf.newPage();
        }
        painter.drawImage(QRect(0, 0, pdf.width(), pdf.height()), image);
    }
    painter.end();
    return {};
}

} // namespace daylayer::app
