// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/media/timeline.h"

#include <QElapsedTimer>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QTimer>
#include <QtQmlIntegration>

#include <memory>

class QLocalServer;
class QLocalSocket;
class QProcess;
class QTemporaryDir;

namespace daylayer::app {

// Files with the texts of a project, for videoGraph(); they go with the folder.
struct TextFiles {
    std::shared_ptr<QTemporaryDir> folder;
    QStringList files;
};
[[nodiscard]] TextFiles writeTexts(const core::VideoProject& project);

// Shows a project while it is edited. FFmpeg draws it small, with the same graph as the finished
// video: one picture when it stands still, or all from a place on, with the sound going to the
// computer's sound server.
// shortcut: pictures and sound follow two clocks that start together, so they may drift apart by
// parts of a second; one clock needs the sound to come through Daylayer.
class VideoPlayer : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;
    ~VideoPlayer() override;
    Q_DISABLE_COPY_MOVE(VideoPlayer)

    void show(const core::VideoProject& project, double at);
    void play(const core::VideoProject& project, double at);
    void stop();
    [[nodiscard]] bool isPlaying() const { return m_playing != nullptr; }
    [[nodiscard]] double position() const { return m_position; }
    [[nodiscard]] QImage picture() const { return m_picture; }

signals:
    void pictureChanged();
    void moved();
    void playingChanged();
    void failed(const QString& text);

private:
    void draw();
    void start(bool sound);
    void readPictures();

    core::VideoProject m_project;
    QImage m_picture;
    double m_position = 0;
    // The still picture: while one is drawn, only the last wish counts.
    QPointer<QProcess> m_drawing;
    bool m_drawAgain = false;
    // Playing.
    QPointer<QProcess> m_playing;
    // The pictures come through a socket of our own: unlike a pipe that QProcess reads, it makes
    // FFmpeg wait when Daylayer is a few pictures behind.
    QPointer<QLocalServer> m_server;
    QPointer<QLocalSocket> m_pictures;
    QTimer m_ticks;
    QElapsedTimer m_clock;
    double m_begin = 0;
    qint64 m_shown = 0;
    bool m_ended = false;
};

// The player's picture, as large as it fits.
class VideoView : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QImage picture READ picture WRITE setPicture NOTIFY pictureChanged)

public:
    using QQuickPaintedItem::QQuickPaintedItem;
    [[nodiscard]] QImage picture() const { return m_picture; }
    void setPicture(const QImage& picture);
    void paint(QPainter* painter) override;

signals:
    void pictureChanged();

private:
    QImage m_picture;
};

} // namespace daylayer::app
