// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/media/timeline.h"
#include "media/media_jobs.h"
#include "media/video_player.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QTemporaryDir>
#include <QUrl>
#include <QVariantMap>
#include <QtQmlIntegration>

namespace daylayer::app {

// The video editor (REC-012 to REC-018, REC-027): the files the user brought in, the project made
// of them, its preview and its export. The user's files are only read. The project is kept in
// Daylayer's folder as it is changed, so that it is there again the next time.
class VideoEditor : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(VideoEditorBackend)
    QML_UNCREATABLE("Created in C++")
    // As projectJson() writes it, and for each clip also "start", "length" and "over", the length
    // of its transition.
    Q_PROPERTY(QVariantMap project READ project NOTIFY projectChanged)
    Q_PROPERTY(double length READ length NOTIFY projectChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY projectChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY projectChanged)
    // {file, name, kind: "video", "image" or "sound", seconds, picture}.
    Q_PROPERTY(QVariantList files READ files NOTIFY filesChanged)
    Q_PROPERTY(QImage picture READ picture NOTIFY pictureChanged)
    Q_PROPERTY(double position READ position NOTIFY moved)
    Q_PROPERTY(bool playing READ isPlaying NOTIFY playingChanged)

public:
    explicit VideoEditor(MediaJobs& jobs, QObject* parent = nullptr);

    [[nodiscard]] QVariantMap project() const;
    [[nodiscard]] double length() const { return m_project.length(); }
    [[nodiscard]] bool canUndo() const { return !m_undo.isEmpty(); }
    [[nodiscard]] bool canRedo() const { return !m_redo.isEmpty(); }
    [[nodiscard]] QVariantList files() const { return m_files; }
    [[nodiscard]] QImage picture() const { return m_player.picture(); }
    [[nodiscard]] double position() const { return m_player.position(); }
    [[nodiscard]] bool isPlaying() const { return m_player.isPlaying(); }

    // Reads the project of the last time, once.
    void open();
    // Stops the preview, when the window closes.
    void pause();

    // Brings files in; with `place`, also at the end of the video.
    Q_INVOKABLE void bring(const QList<QUrl>& urls, bool place);
    Q_INVOKABLE void chooseFiles();
    Q_INVOKABLE void forget(const QString& file);
    // Puts a file that was brought in at the end of the video, or music at the playhead. With
    // `over`, a picture goes over the video at the playhead.
    Q_INVOKABLE void place(const QString& path, bool over);
    Q_INVOKABLE void addText();
    Q_INVOKABLE void chooseSubtitles();

    // `kind` is "clips", "texts", "pictures" or "music". Changes that follow each other quickly
    // are undone in one step.
    Q_INVOKABLE void change(const QString& kind, int index, const QVariantMap& values);
    Q_INVOKABLE void changeProject(const QVariantMap& values);
    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE void duplicate(const QString& kind, int index);
    Q_INVOKABLE void remove(const QString& kind, int index);
    Q_INVOKABLE void split();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();

    Q_INVOKABLE void startNew();
    Q_INVOKABLE void openProject();
    Q_INVOKABLE void saveProject();

    Q_INVOKABLE void seek(double at);
    Q_INVOKABLE void playOrPause();
    // `quality` is "small", "middle" or "good".
    Q_INVOKABLE void exportVideo(const QString& quality);
    // The picture at the playhead, as a file for the image editor.
    Q_INVOKABLE void takePicture();

signals:
    void projectChanged();
    void filesChanged();
    void pictureChanged();
    void moved();
    void playingChanged();
    void failed(const QString& text);
    void pictureTaken(const QImage& picture);

private:
    void set(const core::VideoProject& project, const QString& what = {});
    void apply(const core::VideoProject& project);
    void add(const QString& path, bool place);
    void makeThumbnail(const QString& path, double at);
    [[nodiscard]] QVariantMap file(const QString& path) const;
    [[nodiscard]] static QString keptPath();
    [[nodiscard]] static bool read(const QString& path, core::VideoProject& project);
    [[nodiscard]] bool write(const QString& path) const;
    void bringProjectFiles();

    MediaJobs& m_jobs;
    VideoPlayer m_player;
    core::VideoProject m_project;
    QList<core::VideoProject> m_undo;
    QList<core::VideoProject> m_redo;
    QString m_lastChange;
    QElapsedTimer m_sinceChange;
    QTimer m_keep;
    QVariantList m_files;
    QTemporaryDir m_thumbnails;
    int m_thumbnail = 0;
    bool m_opened = false;
};

} // namespace daylayer::app
