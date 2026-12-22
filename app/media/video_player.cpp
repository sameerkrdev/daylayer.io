// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/video_player.h"

#include "program_job.h"

#include <QFile>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPainter>
#include <QProcess>
#include <QTemporaryDir>

#include <algorithm>
#include <cstring>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr int kHeight = 432; // 768 × 432 is exactly 16:9.
constexpr int kFps = 25;

core::VideoProject small(core::VideoProject project) {
    if (const int least = std::min(project.size.width(), project.size.height()); least > kHeight) {
        const double part = static_cast<double>(kHeight) / least;
        project.size = {static_cast<int>(project.size.width() * part / 2) * 2,
                        static_cast<int>(project.size.height() * part / 2) * 2};
    }
    project.fps = std::min(project.fps, kFps);
    return project;
}

QStringList command(const core::VideoProject& project, const TextFiles& texts) {
    return QStringList{u"-nostdin"_s, u"-hide_banner"_s, u"-loglevel"_s, u"error"_s} +
           core::videoGraph(project, texts.files);
}

QImage imageOf(const QByteArray& bytes, const QSize& size) {
    QImage image(size, QImage::Format_RGB32); // Its lines have no gaps at four bytes a pixel.
    std::memcpy(image.bits(), bytes.constData(),
                static_cast<size_t>(std::min(image.sizeInBytes(), bytes.size())));
    return image;
}

} // namespace

TextFiles writeTexts(const core::VideoProject& project) {
    TextFiles result{.folder = std::make_shared<QTemporaryDir>(), .files = {}};
    for (qsizetype i = 0; i < project.texts.size(); ++i) {
        QFile file(result.folder->filePath(u"%1.txt"_s.arg(i)));
        if (file.open(QIODevice::WriteOnly)) {
            file.write(project.texts.at(i).text.toUtf8());
        }
        result.files << file.fileName();
    }
    return result;
}

VideoPlayer::~VideoPlayer() {
    if (m_playing != nullptr) {
        m_playing->disconnect(this);
        m_playing->kill();
        m_playing->waitForFinished(1000);
    }
}

void VideoPlayer::show(const core::VideoProject& project, double at) {
    stop();
    m_project = small(project);
    m_position = std::clamp(at, 0.0, m_project.length());
    emit moved();
    m_drawAgain = true;
    if (m_drawing == nullptr) {
        draw();
    }
}

void VideoPlayer::draw() {
    m_drawAgain = false;
    if (m_project.clips.isEmpty()) {
        m_picture = {};
        emit pictureChanged();
        return;
    }
    const core::VideoProject rest = core::onePictureAt(m_project, m_position);
    const TextFiles texts = writeTexts(rest);
    const QSize size = rest.size;
    QStringList arguments;
    for (const QString& argument : command(rest, texts)) {
        if (argument == "-i"_L1) { // With more, it reads many pictures ahead for nothing.
            arguments << u"-threads"_s << u"1"_s;
        }
        arguments << argument;
    }
    // [a] has to go somewhere, or FFmpeg refuses the graph.
    m_drawing = runProgram(
        {.command = QStringList{u"ffmpeg"_s} + arguments +
                    QStringList{u"-map"_s, u"[v]"_s, u"-frames:v"_s, u"1"_s, u"-f"_s, u"rawvideo"_s,
                                u"-pix_fmt"_s, u"bgr0"_s, u"pipe:1"_s, u"-map"_s, u"[a]"_s, u"-t"_s,
                                u"0.04"_s, u"-f"_s, u"null"_s, u"-"_s},
         .input = {},
         .limit = std::chrono::seconds(10)},
        this, [this, texts, size](const ProgramResult& result) {
            m_drawing = nullptr;
            if (m_drawAgain) {
                draw();
                return;
            }
            if (m_playing != nullptr) {
                return;
            }
            if (result.output.size() >= qsizetype{size.width()} * size.height() * 4) {
                m_picture = imageOf(result.output, size);
                emit pictureChanged();
            } else {
                emit failed(QString::fromUtf8(result.error).trimmed().section(u'\n', 0, 1));
            }
        });
}

void VideoPlayer::play(const core::VideoProject& project, double at) {
    stop();
    m_project = small(project);
    if (m_project.clips.isEmpty()) {
        return;
    }
    // From the start again when it stands at the end.
    m_begin = at >= m_project.length() - 0.1 ? 0 : std::max(at, 0.0);
    m_position = m_begin;
    start(true);
}

void VideoPlayer::start(bool sound) {
    const core::VideoProject rest = core::startingAt(m_project, m_begin);
    const TextFiles texts = writeTexts(rest);
    auto* process = new QProcess(this);
    m_playing = process;
    m_shown = 0;
    m_ended = false;
    constexpr qint64 kAhead = 8;
    const qint64 most = kAhead * rest.size.width() * rest.size.height() * 4;
    m_server = new QLocalServer(process);
    connect(m_server, &QLocalServer::newConnection, this, [this, most] {
        m_pictures = m_server->nextPendingConnection();
        m_pictures->setReadBufferSize(most);
    });
    // In the folder that is there for the texts, which only this user can open.
    const QString socket = texts.folder->filePath(u"pictures"_s);
    if (!m_server->listen(socket)) {
        emit failed(m_server->errorString());
    }
    connect(process, &QProcess::finished, this,
            [this, process, sound, texts](int code, QProcess::ExitStatus status) {
                m_ended = true;
                if (status == QProcess::NormalExit && code != 0 && m_playing == process) {
                    process->deleteLater();
                    m_playing = nullptr;
                    if (sound) { // Maybe only the sound server is missing.
                        m_begin = m_position;
                        start(false);
                        return;
                    }
                    emit failed(QString::fromUtf8(process->readAllStandardError())
                                    .trimmed()
                                    .section(u'\n', 0, 1));
                    m_ticks.stop();
                    emit playingChanged();
                }
            });
    connect(process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            emit failed(tr("FFmpeg is not installed."));
            stop();
        }
    });
    process->setStandardInputFile(QProcess::nullDevice());
    process->start(
        u"ffmpeg"_s,
        command(rest, texts) +
            QStringList{u"-map"_s, u"[v]"_s, u"-f"_s, u"rawvideo"_s, u"-pix_fmt"_s, u"bgr0"_s,
                        u"unix:"_s + socket, u"-map"_s, u"[a]"_s, u"-f"_s} +
            (sound ? QStringList{u"pulse"_s, u"-name"_s, u"Daylayer"_s, u"Daylayer video editor"_s}
                   : QStringList{u"null"_s, u"-"_s}));
    m_ticks.disconnect(this);
    connect(&m_ticks, &QTimer::timeout, this, &VideoPlayer::readPictures);
    m_ticks.start(1000 / kFps / 2);
    emit playingChanged();
}

void VideoPlayer::readPictures() {
    if (m_playing == nullptr) {
        return;
    }
    const qint64 ready = m_pictures == nullptr ? 0 : m_pictures->bytesAvailable();
    const QSize size = m_project.size;
    const qint64 bytes = qint64{size.width()} * size.height() * 4;
    if (m_shown == 0) {
        m_clock.start(); // Runs from the first picture on.
    }
    const qint64 due = 1 + (m_clock.elapsed() * m_project.fps / 1000);
    QByteArray last;
    while (m_shown < due && m_pictures != nullptr && m_pictures->bytesAvailable() >= bytes) {
        last = m_pictures->read(bytes);
        ++m_shown;
    }
    if (!last.isEmpty()) {
        m_picture = imageOf(last, size);
        m_position =
            std::min(m_begin + (static_cast<double>(m_shown) / m_project.fps), m_project.length());
        emit pictureChanged();
        emit moved();
    }
    if (m_ended && ready < bytes) {
        stop();
    }
}

void VideoPlayer::stop() {
    m_ticks.stop();
    if (m_playing == nullptr) {
        return;
    }
    QProcess* process = std::exchange(m_playing, nullptr);
    process->disconnect(this);
    connect(process, &QProcess::finished, process, &QObject::deleteLater);
    if (process->state() == QProcess::NotRunning) {
        process->deleteLater();
    } else {
        process->kill();
    }
    emit playingChanged();
}

void VideoView::setPicture(const QImage& picture) {
    m_picture = picture;
    emit pictureChanged();
    update();
}

void VideoView::paint(QPainter* painter) {
    if (m_picture.isNull()) {
        return;
    }
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(boundingRect(), m_picture);
}

} // namespace daylayer::app
