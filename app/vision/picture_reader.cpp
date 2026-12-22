// SPDX-License-Identifier: GPL-3.0-or-later
#include "vision/picture_reader.h"

#include "preferences.h"
#include "program_job.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFuture>
#include <QImageReader>
#include <QLocale>
#include <QObject>
#include <QPainter>
#include <QPromise>
#include <QStandardPaths>
#include <QThreadPool>

#include <algorithm>
#include <memory>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

const QString kTextProgram = u"tesseract"_s;
const QString kCodeProgram = u"zbarimg"_s;
constexpr int kSmall =
    2500; // Pixels; the text in smaller pictures is read better at twice the size.
constexpr int kMargin = 20;

QString tr(const char* text) {
    return QCoreApplication::translate("PictureReader", text);
}

bool has(const QString& program) {
    return !QStandardPaths::findExecutable(program).isEmpty();
}

// The picture as both programs like it: grey, large enough, on white.
QByteArray prepared(const QImage& picture) {
    if (picture.isNull()) {
        return {};
    }
    QImage image = picture;
    image.setDevicePixelRatio(1);
    if (std::max(image.width(), image.height()) < kSmall) {
        image = image.scaled(image.size() * 2, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    // On white: see-through parts would turn black, and text at the very edge is missed.
    QImage flat(image.size() + QSize(2 * kMargin, 2 * kMargin), QImage::Format_RGB32);
    flat.fill(Qt::white);
    {
        QPainter painter(&flat);
        painter.drawImage(kMargin, kMargin, image);
    }
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    flat.convertToFormat(QImage::Format_Grayscale8).save(&buffer, "PNG");
    return png;
}

// What is known so far, shared by the steps of one reading.
struct Work {
    QObject* context = nullptr;
    ReadingDone done;
    QByteArray png;
    Reading reading;
    bool gentle = false;
    int open = 0; // Programs still at work.

    void finish() {
        if (--open == 0) {
            done(reading);
        }
    }
};
using SharedWork = std::shared_ptr<Work>;

void readText(const SharedWork& work, const QStringList& languages, core::PageLayout layout) {
    runProgram({.command = QStringList{kTextProgram} + core::textArguments(languages, layout),
                .input = work->png,
                .gentle = work->gentle},
               work->context, [work, languages, layout](const ProgramResult& result) {
                   work->reading.text = core::cleanReading(QString::fromUtf8(result.output));
                   if (!result.ok) {
                       work->reading.problem = tr("Tesseract could not read the picture.");
                   } else if (work->reading.text.isEmpty() && !work->gentle &&
                              layout == core::PageLayout::Automatic) {
                       readText(work, languages, core::PageLayout::OneBlock);
                       return;
                   }
                   work->finish();
               });
}

void findLanguages(const SharedWork& work) {
    runProgram(
        {.command = {kTextProgram, u"--list-langs"_s}, .input = {}}, work->context,
        [work](const ProgramResult& result) {
            // Older versions write the list where errors go.
            const QStringList languages = core::readingLanguages(
                preferences::readerLanguages(),
                core::installedLanguages(QString::fromUtf8(result.output + result.error)),
                QLocale::languageToCode(QLocale::system().language(), QLocale::ISO639Part2T));
            if (languages.isEmpty()) {
                work->reading.problem = tr("Tesseract has no language yet. Install one, such as "
                                           "tesseract-ocr-eng.");
                work->finish();
                return;
            }
            readText(work, languages, core::PageLayout::Automatic);
        });
}

void findCodes(const SharedWork& work) {
    runProgram({.command = QStringList{kCodeProgram} + core::codeArguments(), .input = work->png},
               work->context, [work](const ProgramResult& result) {
                   // It also "fails" when there is no code.
                   work->reading.codes = core::readCodes(result.output);
                   work->finish();
               });
}

// `load` runs on another thread: a large picture takes a while to decode and to write as PNG.
void read(const std::function<QImage()>& load, bool index, QObject* context,
          const ReadingDone& done) {
    auto promise = std::make_shared<QPromise<QByteArray>>();
    promise->start();
    QFuture<QByteArray> png = promise->future();
    png.then(context, [index, context, done](const QByteArray& bytes) {
        auto work = std::make_shared<Work>();
        work->context = context;
        work->done = done;
        work->png = bytes;
        work->gentle = index;
        work->reading.missing = missingReaders();
        const bool text = !work->reading.missing.contains(kTextProgram);
        const bool codes = !index && !work->reading.missing.contains(kCodeProgram);
        if (bytes.isEmpty()) {
            work->reading.problem = tr("Could not read the picture.");
        }
        if (bytes.isEmpty() || (!text && !codes)) {
            done(work->reading);
            return;
        }
        work->open = (text ? 1 : 0) + (codes ? 1 : 0);
        if (text) {
            findLanguages(work);
        }
        if (codes) {
            findCodes(work);
        }
    });
    QThreadPool::globalInstance()->start([promise, load] {
        promise->addResult(prepared(load()));
        promise->finish();
    });
}

QImage loadFile(const QString& path) {
    QImageReader reader(path);
    reader.setAutoTransform(true); // As the camera was held.
    return reader.read();
}

} // namespace

QStringList missingReaders() {
    QStringList result;
    for (const QString& program : {kTextProgram, kCodeProgram}) {
        if (!has(program)) {
            result.append(program);
        }
    }
    return result;
}

void readPicture(const QImage& picture, QObject* context, const ReadingDone& done) {
    read([picture] { return picture; }, false, context, done);
}

void readPictureFile(const QString& path, QObject* context, const ReadingDone& done) {
    read([path] { return loadFile(path); }, false, context, done);
}

void indexPictureFile(const QString& path, QObject* context, const ReadingDone& done) {
    read([path] { return loadFile(path); }, true, context, done);
}

} // namespace daylayer::app
