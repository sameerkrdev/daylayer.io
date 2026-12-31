// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/media/tools.h"
#include "media/video_player.h"

#include <QImage>
#include <QObject>
#include <QTemporaryDir>
#include <QtQmlIntegration>

namespace daylayer::app {

// Shows one file of the file tools: a video or a sound that plays, a picture, or the first page
// of a PDF.
class FilePreview : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QImage picture READ picture NOTIFY pictureChanged)
    // Its width by its height.
    Q_PROPERTY(double shape READ shape NOTIFY pictureChanged)
    Q_PROPERTY(double position READ position NOTIFY moved)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)

public:
    explicit FilePreview(QObject* parent = nullptr);

    // `kind` as Media::kindOf() gives it; another one for no file.
    void show(const core::MediaFile& file, const QString& kind);
    [[nodiscard]] QImage picture() const { return m_picture; }
    [[nodiscard]] double shape() const {
        return m_picture.isNull() ? 1 : static_cast<double>(m_picture.width()) / m_picture.height();
    }
    [[nodiscard]] double position() const { return m_player.position(); }
    [[nodiscard]] bool playing() const { return m_player.isPlaying(); }

    Q_INVOKABLE void toggle();
    Q_INVOKABLE void seek(double seconds);
    void stop();

signals:
    void pictureChanged();
    void moved();
    void playingChanged();

private:
    void setPicture(const QImage& picture);

    VideoPlayer m_player;
    core::VideoProject m_project; // The file alone; without clips if it does not play.
    QImage m_picture;
    QTemporaryDir m_folder;
    int m_shown = 0; // Counts, so that a slow answer for an earlier file is left out.
};

} // namespace daylayer::app
