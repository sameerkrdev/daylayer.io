// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/file_preview.h"

#include "media/pictures.h"
#include "program_job.h"

#include <QPointer>
#include <QThreadPool>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {
constexpr int kLongest = 1600; // Pixels, enough for the window.
} // namespace

FilePreview::FilePreview(QObject* parent) : QObject(parent) {
    connect(&m_player, &VideoPlayer::pictureChanged, this, [this] {
        if (!m_project.clips.isEmpty()) {
            setPicture(m_player.picture());
        }
    });
    connect(&m_player, &VideoPlayer::moved, this, &FilePreview::moved);
    connect(&m_player, &VideoPlayer::playingChanged, this, &FilePreview::playingChanged);
}

void FilePreview::setPicture(const QImage& picture) {
    m_picture = picture;
    emit pictureChanged();
}

void FilePreview::show(const core::MediaFile& file, const QString& kind) {
    const int shown = ++m_shown;
    m_project = {};
    setPicture({});
    const core::MediaInfo& info = file.info;
    if (kind == u"image") {
        QThreadPool::globalInstance()->start([guard = QPointer(this), shown, path = file.path] {
            QImage picture = readPicture(path);
            if (std::max(picture.width(), picture.height()) > kLongest) {
                picture = picture.scaled(kLongest, kLongest, Qt::KeepAspectRatio,
                                         Qt::SmoothTransformation);
            }
            QMetaObject::invokeMethod(
                qApp,
                [guard, shown, picture] {
                    if (guard != nullptr && guard->m_shown == shown) {
                        guard->setPicture(picture);
                    }
                },
                Qt::QueuedConnection);
        });
    } else if (kind == u"pdf") {
        runProgram({.command = {u"pdftoppm"_s, u"-f"_s, u"1"_s, u"-l"_s, u"1"_s, u"-scale-to"_s,
                                QString::number(kLongest), u"-png"_s, file.path},
                    .input = {}},
                   this, [this, shown](const ProgramResult& result) {
                       if (m_shown == shown) {
                           setPicture(QImage::fromData(result.output));
                       }
                   });
    } else if (info.seconds > 0 && (info.video || info.audio)) {
        core::VideoClip clip;
        clip.file = file.path;
        clip.sound = info.audio;
        clip.to = info.seconds;
        clip.whole = info.seconds;
        if (info.video && !info.size.isEmpty()) {
            m_project.size = info.size;
        } else { // The player plays what is in the picture, so a sound gets one.
            clip.file = m_folder.filePath(u"black.png"_s);
            clip.image = true;
            clip.sound = false;
            clip.whole = 0;
            QImage black(16, 16, QImage::Format_RGB32);
            black.fill(Qt::black);
            black.save(clip.file);
            m_project.size = {64, 64};
            core::VideoMusic music;
            music.file = file.path;
            music.to = info.seconds;
            music.whole = info.seconds;
            music.volume = 1;
            m_project.music << music;
        }
        m_project.clips << clip;
    }
    m_player.show(m_project, 0);
}

void FilePreview::toggle() {
    if (playing()) {
        m_player.show(m_project, position());
    } else {
        m_player.play(m_project, position());
    }
}

void FilePreview::seek(double seconds) {
    m_player.show(m_project, seconds);
}

void FilePreview::stop() {
    if (playing()) {
        toggle();
    }
}

} // namespace daylayer::app
