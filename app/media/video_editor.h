// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/media/timeline.h"
#include "media/clip_previews.h"
#include "media/media_jobs.h"
#include "media/video_player.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QTemporaryDir>
#include <QUrl>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <memory>

class QProcess;

namespace daylayer::app {

// The video editor (REC-012 to REC-018, REC-027): the files the user brought in, the project made
// of them, its preview and its export. The user's files are only read. The project is kept in
// Daylayer's folder as it is changed, so that it is there again the next time.
class VideoEditor : public QObject {
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(VideoEditor)
    QML_NAMED_ELEMENT(VideoEditorBackend)
    QML_UNCREATABLE("Created in C++")
    // As projectJson() writes it, and for each clip and picture also "length", for each clip
    // "start" and "over", the length of its transition.
    Q_PROPERTY(QVariantMap project READ project NOTIFY projectChanged)
    Q_PROPERTY(double length READ length NOTIFY projectChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY projectChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY projectChanged)
    // {file, name, kind: "video", "image" or "sound", seconds, picture}.
    Q_PROPERTY(QVariantList files READ files NOTIFY filesChanged)
    Q_PROPERTY(daylayer::app::ClipPreviews* previews READ previews CONSTANT)
    // The project's name, and whether its last change is kept already.
    Q_PROPERTY(QString name READ name NOTIFY savedChanged)
    Q_PROPERTY(QString path READ path NOTIFY savedChanged) // Empty while nothing is in it.
    Q_PROPERTY(bool saved READ isSaved NOTIFY savedChanged)
    // Speech is being written down, for subtitles.
    Q_PROPERTY(bool listening READ isListening NOTIFY listeningChanged)
    Q_PROPERTY(QStringList fonts READ fonts CONSTANT)
    Q_PROPERTY(QImage picture READ picture NOTIFY pictureChanged)
    Q_PROPERTY(double position READ position NOTIFY moved)
    Q_PROPERTY(bool playing READ isPlaying NOTIFY playingChanged)

public:
    explicit VideoEditor(MediaJobs& jobs, QObject* parent = nullptr);
    ~VideoEditor() override;

    [[nodiscard]] QVariantMap project() const;
    [[nodiscard]] double length() const { return m_project.length(); }
    [[nodiscard]] bool canUndo() const { return !m_undo.isEmpty(); }
    [[nodiscard]] bool canRedo() const { return !m_redo.isEmpty(); }
    [[nodiscard]] QVariantList files() const { return m_files; }
    [[nodiscard]] ClipPreviews* previews() { return &m_previews; }
    [[nodiscard]] static QStringList fonts();
    [[nodiscard]] QString name() const;
    [[nodiscard]] bool isSaved() const { return m_saved; }
    [[nodiscard]] bool isListening() const { return m_listening != nullptr; }
    [[nodiscard]] QImage picture() const { return m_player.picture(); }
    [[nodiscard]] double position() const { return m_player.position(); }
    [[nodiscard]] bool isPlaying() const { return m_player.isPlaying(); }

    // Reads the project that was changed last, once.
    void open();
    // Stops the preview, when the window closes.
    void pause();

    // Brings files in. `spot` says where they go in the video: {} for nowhere, "end" as the kind
    // for where place() puts it, or {kind, track, at}
    // with kind "clips" or "pictures"; a sound always goes to a track of its own kind.
    // Brings a file in, unless it is there, and puts it in its `spot`, as placeAt() does.
    Q_INVOKABLE void add(const QString& path, const QVariantMap& spot);
    Q_INVOKABLE void bring(const QList<QUrl>& urls, const QVariantMap& spot);
    Q_INVOKABLE void chooseFiles();
    Q_INVOKABLE void forget(const QString& file);
    // Puts a file that was brought in at the end of the video, or music at the playhead. With
    // `over`, a picture goes over the video at the playhead.
    Q_INVOKABLE void place(const QString& path, bool over);
    Q_INVOKABLE void placeAt(const QString& path, const QVariantMap& wanted);
    // At the playhead; without words, "Your text".
    Q_INVOKABLE void addText(const QString& words = {});
    Q_INVOKABLE void chooseSubtitles();
    // Writes down what is said in the video, on this computer, with the speech model that
    // Dictation uses (REC-022).
    Q_INVOKABLE void listenForSubtitles();
    Q_INVOKABLE void stopListening();

    // `kind` is "clips", "texts", "pictures" or "music". Changes that follow each other quickly
    // are undone in one step.
    Q_INVOKABLE void change(const QString& kind, int index, const QVariantMap& values);
    // While something is dragged all changes are one step, however long it takes.
    Q_INVOKABLE void hold(bool on);
    // Moves an item to another place and track, where it covers no other. From "pictures" to
    // "clips" and back too. Gives its new index.
    Q_INVOKABLE int moveTo(const QString& kind, int index, const QVariantMap& spot);
    Q_INVOKABLE void addTrack(const QString& kind);
    Q_INVOKABLE void removeTrack(const QString& kind, int track);
    Q_INVOKABLE void changeProject(const QVariantMap& values);
    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE void duplicate(const QString& kind, int index);
    Q_INVOKABLE void remove(const QString& kind, int index);
    // Cuts this item at the playhead, or without one the clip that is shown.
    Q_INVOKABLE void split(const QString& kind, int index);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();

    // Each project is a file of its own in Daylayer's data folder and saves itself. It gets its
    // name from the first thing in it.
    // {path, name, film, changed}, the last one changed first.
    Q_INVOKABLE [[nodiscard]] static QVariantList projects();
    Q_INVOKABLE void startNew();
    // Opens one of these, or a copy of one from elsewhere.
    Q_INVOKABLE void openPath(const QString& path);
    Q_INVOKABLE void openProject();
    Q_INVOKABLE void saveProject();   // A copy, where the user wants.
    Q_INVOKABLE void removeProject(); // To the trash.
    [[nodiscard]] QString path() const { return m_path; }

    Q_INVOKABLE void seek(double at);
    Q_INVOKABLE void playOrPause();
    // As core::videoExport() and core::resized() take them.
    // `next` is the tool that opens with the video then, as UseIn knows it.
    Q_INVOKABLE void exportVideo(const QString& format, const QString& quality, int height,
                                 const QString& next = {});
    // Holds the picture at the playhead for two seconds.
    Q_INVOKABLE void freeze();
    // Asks for a .cube file with colours for a clip or a picture.
    Q_INVOKABLE void chooseLut(const QString& kind, int index);
    // The picture at the playhead, as a file for the image editor.
    Q_INVOKABLE void takePicture();

signals:
    void projectChanged();
    void filesChanged();
    void pictureChanged();
    void moved();
    void playingChanged();
    void savedChanged();
    void listeningChanged();
    void failed(const QString& text);
    void pictureTaken(const QImage& picture);

private:
    void set(const core::VideoProject& project, const QString& what = {});
    void apply(const core::VideoProject& project);
    void setSaved(bool saved);
    void keep();
    void makeThumbnail(const QString& path, double at);
    [[nodiscard]] QVariantMap file(const QString& path) const;
    void show(const core::VideoProject& project, const QString& path);
    void addTexts(const QList<core::VideoText>& texts);
    void writeDown(const std::shared_ptr<QTemporaryDir>& folder);
    void setListening(QProcess* process);
    [[nodiscard]] bool nameIt();
    [[nodiscard]] static bool read(const QString& path, core::VideoProject& project);
    [[nodiscard]] bool write(const QString& path) const;
    void bringProjectFiles();

    MediaJobs& m_jobs;
    VideoPlayer m_player;
    core::VideoProject m_project;
    QString m_path;
    QPointer<QProcess> m_listening;
    QList<core::VideoProject> m_undo;
    QList<core::VideoProject> m_redo;
    QString m_lastChange;
    QElapsedTimer m_sinceChange;
    QTimer m_keep;
    QVariantList m_files;
    QTemporaryDir m_thumbnails;
    int m_thumbnail = 0;
    ClipPreviews m_previews;
    bool m_opened = false;
    bool m_saved = true;
    bool m_held = false;
    bool m_heldStep = false; // What is held has its step to undo.
};

} // namespace daylayer::app
