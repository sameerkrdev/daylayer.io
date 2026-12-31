// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/clip_previews.h"

#include "core/media/timeline.h"
#include "program_job.h"

#include <QImageReader>
#include <QPainter>

#include <algorithm>
#include <cmath>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr int kFilmHeight = 48;
constexpr int kMostPictures = 120;
constexpr int kPeaksASecond = 50;

} // namespace

void ClipPreviews::add(const QString& file, const QString& kind, double seconds, bool sound) {
    if (m_previews.contains(file)) {
        return;
    }
    ClipPreview& preview = m_previews[file];
    if (kind == u"image") {
        QImageReader reader(file);
        reader.setAutoTransform(true);
        if (const QSize size = reader.size(); size.height() > kFilmHeight) {
            reader.setScaledSize(
                size.scaled(kFilmHeight * 4, kFilmHeight * 4, Qt::KeepAspectRatio));
        }
        preview.film = reader.read();
        preview.pictures = 1;
        emit ready(file);
        return;
    }
    const QStringList start{u"ffmpeg"_s, u"-nostdin"_s, u"-loglevel"_s,
                            u"error"_s,  u"-threads"_s, u"2"_s};
    const QStringList input{u"-i"_s, u"file:"_s + file};
    if (kind == u"video") {
        constexpr double kLeast = 0.5;
        // Of a long one only the pictures that need no others are read, which is much faster.
        constexpr double kLong = 120;
        const double step = std::max(kLeast, seconds / kMostPictures);
        const int pictures = std::max(1, static_cast<int>(seconds / step));
        m_waiting << Work{
            .file = file,
            .command =
                start +
                (seconds > kLong ? QStringList{u"-skip_frame"_s, u"nokey"_s} : QStringList()) +
                input +
                QStringList{
                    u"-an"_s, u"-sn"_s, u"-vf"_s,
                    u"fps=1/%1,scale=-2:%2,tile=%3x1"_s.arg(step).arg(kFilmHeight).arg(pictures),
                    u"-frames:v"_s, u"1"_s, u"-f"_s, u"image2pipe"_s, u"-c:v"_s, u"png"_s,
                    u"pipe:1"_s},
            .film = true,
            .pictures = pictures,
            .step = step};
    }
    if (kind == u"pdf") {
        m_waiting << Work{.file = file,
                          .command = {u"pdftoppm"_s, u"-f"_s, u"1"_s, u"-l"_s, u"1"_s,
                                      u"-scale-to"_s, QString::number(kFilmHeight * 4), u"-png"_s,
                                      file},
                          .film = true,
                          .pictures = 1};
    }
    if (sound) {
        constexpr double kHour = 3600;
        const int rate = seconds > kHour ? 2000 : 8000; // So that a long one stays small.
        m_waiting << Work{.file = file,
                          .command =
                              start + input +
                              QStringList{u"-vn"_s, u"-ac"_s, u"1"_s, u"-ar"_s,
                                          QString::number(rate), u"-f"_s, u"s16le"_s, u"pipe:1"_s},
                          .each = rate / kPeaksASecond};
    }
    next();
}

void ClipPreviews::forget(const QString& file) {
    m_previews.remove(file);
    m_waiting.removeIf([&file](const Work& work) { return work.file == file; });
}

const ClipPreview* ClipPreviews::find(const QString& file) const {
    const auto found = m_previews.constFind(file);
    return found == m_previews.cend() ? nullptr : &*found;
}

void ClipPreviews::next() {
    if (m_working || m_waiting.isEmpty()) {
        return;
    }
    m_working = true;
    const Work work = m_waiting.takeFirst();
    constexpr std::chrono::minutes kLimit{10};
    runProgram({.command = work.command, .input = {}, .limit = kLimit}, this,
               [this, work](const ProgramResult& result) {
                   m_working = false;
                   if (result.ok) {
                       take(work, result.output);
                   }
                   next();
               });
}

void ClipPreviews::take(const Work& work, const QByteArray& output) {
    const auto found = m_previews.find(work.file);
    if (found == m_previews.end()) {
        return; // Taken off the list meanwhile.
    }
    if (work.film) {
        found->film = QImage::fromData(output).convertToFormat(QImage::Format_RGB32);
        found->pictures = work.pictures;
        found->step = work.step;
    } else {
        found->peaks = core::soundPeaks(output, work.each);
    }
    emit ready(work.file);
}

ClipStrip::ClipStrip(QQuickItem* parent) : QQuickPaintedItem(parent) {
    connect(this, &ClipStrip::changed, this, [this] { update(); });
}

void ClipStrip::setPreviews(ClipPreviews* previews) {
    m_previews = previews;
    if (previews != nullptr) {
        connect(previews, &ClipPreviews::ready, this, [this](const QString& file) {
            if (file == m_file) {
                update();
            }
        });
    }
    emit changed();
}

void ClipStrip::paint(QPainter* painter) {
    const ClipPreview* preview = m_previews == nullptr ? nullptr : m_previews->find(m_file);
    if (preview == nullptr) {
        return;
    }
    if (m_cover) {
        paintCover(painter, *preview);
        return;
    }
    const double wave = preview->peaks.isEmpty() ? 0 : height() * m_wave;
    if (!preview->film.isNull()) {
        paintFilm(painter, *preview, height() - wave);
    }
    if (wave > 0) {
        paintWave(painter, *preview, height() - wave);
    }
}

void ClipStrip::paintCover(QPainter* painter, const ClipPreview& preview) const {
    if (preview.film.isNull()) {
        return;
    }
    // A little into it, as many videos begin with black.
    const QSizeF cell(static_cast<double>(preview.film.width()) / preview.pictures,
                      preview.film.height());
    const QSizeF part = size().scaled(cell, Qt::KeepAspectRatio);
    const int which = preview.pictures / 4;
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(boundingRect(), preview.film,
                       QRectF((which * cell.width()) + ((cell.width() - part.width()) / 2),
                              (cell.height() - part.height()) / 2, part.width(), part.height()));
}

void ClipStrip::paintFilm(QPainter* painter, const ClipPreview& preview, double height) const {
    const double cell = static_cast<double>(preview.film.width()) / preview.pictures;
    const double shown = cell * height / preview.film.height(); // The width of one here.
    if (shown < 1) {
        return;
    }
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    const int last = static_cast<int>((m_skipped + width()) / shown);
    for (int i = static_cast<int>(m_skipped / shown); i <= last; ++i) {
        const double x = i * shown;
        const int which =
            preview.step <= 0
                ? 0
                : std::clamp(static_cast<int>((m_from + (x * m_perPixel)) / preview.step), 0,
                             preview.pictures - 1);
        painter->drawImage(QRectF(x - m_skipped, 0, shown, height), preview.film,
                           QRectF(which * cell, 0, cell, preview.film.height()));
    }
}

void ClipStrip::paintWave(QPainter* painter, const ClipPreview& preview, double top) const {
    const double room = height() - top;
    const qsizetype count = preview.peaks.size();
    for (int x = 0; x < static_cast<int>(width()); ++x) {
        const double at = (m_from + ((x + m_skipped) * m_perPixel)) * kPeaksASecond;
        const auto first = static_cast<qsizetype>(std::max(0.0, at));
        const auto last =
            std::max(first + 1, static_cast<qsizetype>(at + (m_perPixel * kPeaksASecond)));
        int most = 0;
        for (qsizetype i = first; i < std::min(last, count); ++i) {
            most = std::max(most, int{static_cast<uchar>(preview.peaks.at(i))});
        }
        constexpr double kLoudest = 255;
        const double tall = std::max(1.0, room * most / kLoudest);
        painter->fillRect(QRectF(x, height() - ((room + tall) / 2), 1, tall), m_waveColor);
    }
}

} // namespace daylayer::app
