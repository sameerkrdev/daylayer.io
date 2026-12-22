// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "media/media_jobs.h"
#include "media/video_editor.h"

#include <QObject>
#include <QPointer>
#include <QUrl>
#include <QVariantList>
#include <QtQmlIntegration>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

// The media app (MED, DWN, REC-012; ADR 0043): tools for videos, sounds, pictures and PDFs, a
// downloader and the video editor in one window, next to the image editor. What one part made goes
// on to another with one click. FFmpeg, yt-dlp, Poppler and Ghostscript do the work, each only if
// it is installed. Only a download uses the network, when the user starts it.
class Media : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(MediaBackend)
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(daylayer::app::VideoEditor* editor READ editor CONSTANT)
    Q_PROPERTY(QString page READ page WRITE setPage NOTIFY pageChanged) // "tools" or "editor".
    Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY pageChanged)
    // The files to work on: {path, name, details}.
    Q_PROPERTY(QVariantList files READ files NOTIFY filesChanged)
    Q_PROPERTY(QVariantList jobs READ jobs NOTIFY jobsChanged)
    // What the chosen tool needs and is not installed; empty if all is there.
    Q_PROPERTY(QString missing READ missing NOTIFY pageChanged)

public:
    explicit Media(QQmlEngine& engine, QObject* parent = nullptr);

    // Opens its window, or brings it to the front. An empty tool leaves the one that was chosen.
    void open(const QString& page, const QString& tool, const QStringList& paths,
              const QString& activationToken);

    [[nodiscard]] VideoEditor* editor() { return &m_editor; }
    [[nodiscard]] QString page() const { return m_page; }
    void setPage(const QString& page);
    [[nodiscard]] QString tool() const { return m_tool; }
    void setTool(const QString& tool);
    [[nodiscard]] QVariantList files() const;
    [[nodiscard]] QVariantList jobs() const { return m_jobs.list(); }
    [[nodiscard]] QString missing() const;

    Q_INVOKABLE void chooseFiles();
    Q_INVOKABLE void addFiles(const QList<QUrl>& urls);
    Q_INVOKABLE void removeFile(int index);
    // Works on the files with the chosen tool; a message for the user if it cannot.
    Q_INVOKABLE QString start(const QVariantMap& options);
    Q_INVOKABLE void stop(int job) { m_jobs.stop(job); }
    Q_INVOKABLE void clearJobs() { m_jobs.clear(); }

    // What to do with a file that was made.
    Q_INVOKABLE static void openFile(const QString& path);
    Q_INVOKABLE static void showInFolder(const QString& path);
    Q_INVOKABLE void toTools(const QString& path);
    Q_INVOKABLE void toEditor(const QString& path);
    // "video", "image", "sound", "pdf", or empty for another file or a folder.
    Q_INVOKABLE static QString kindOf(const QString& path);
    Q_INVOKABLE void editImage(const QString& path) { emit imageWanted(path); }

signals:
    void pageChanged();
    void filesChanged();
    void jobsChanged();
    // For the image editor; an empty path asks for the user to choose.
    void imageWanted(const QString& path);

private:
    void add(const QString& path);
    [[nodiscard]] bool suits(const QString& path) const;
    [[nodiscard]] QString freeTarget(const QString& folder, const QString& base,
                                     const QString& ending) const;
    void startOne(const QList<core::MediaFile>& files, const QVariantMap& options,
                  QString& problem);

    QQmlEngine& m_engine;
    MediaJobs m_jobs;
    VideoEditor m_editor;
    QPointer<QQuickWindow> m_window;
    QString m_page = QStringLiteral("tools");
    QString m_tool = QStringLiteral("compress");
    QList<core::MediaFile> m_files;
};

} // namespace daylayer::app
