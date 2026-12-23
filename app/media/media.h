// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "media/media_jobs.h"
#include "media/video_editor.h"

#include <QObject>
#include <QPointer>
#include <QUrl>
#include <QVariantList>
#include <QtQmlIntegration>

#include <functional>
#include <memory>

class QNetworkAccessManager;
class QProcess;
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
    // What is behind the web address, once lookUp() found it: {link, title, who, site, seconds,
    // height, picture, subtitles, videos, silent, sounds, pictures}, each choice as {name, kind,
    // size, format, url}. Empty before; {problem} if there is nothing.
    Q_PROPERTY(QVariantMap found READ found NOTIFY foundChanged)
    Q_PROPERTY(bool looking READ looking NOTIFY foundChanged)

public:
    explicit Media(QQmlEngine& engine, QObject* parent = nullptr);
    ~Media() override;
    Q_DISABLE_COPY_MOVE(Media)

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
    [[nodiscard]] QVariantMap found() const { return m_found; }
    [[nodiscard]] bool looking() const { return m_lookUp != nullptr; }

    Q_INVOKABLE void chooseFiles();
    Q_INVOKABLE void addFiles(const QList<QUrl>& urls);
    Q_INVOKABLE void removeFile(int index);
    // Works on the files with the chosen tool; a message for the user if it cannot.
    Q_INVOKABLE QString start(const QVariantMap& options);
    // Asks yt-dlp what there is at `link`. Goes online, so only when the user asks for it.
    Q_INVOKABLE void lookUp(const QString& link);
    // Saves one choice of `found`; a message for the user if it cannot. "sound" makes an MP3.
    Q_INVOKABLE QString download(const QString& format, bool subtitles);
    Q_INVOKABLE void savePictureFrom(const QString& url);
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
    void foundChanged();
    // For the image editor; an empty path asks for the user to choose.
    void imageWanted(const QString& path);

private:
    void add(const QString& path);
    [[nodiscard]] bool suits(const QString& path) const;
    [[nodiscard]] QString freeTarget(const QString& folder, const QString& base,
                                     const QString& ending) const;
    void startOne(const QList<core::MediaFile>& files, const QVariantMap& options,
                  QString& problem);

    // The picture at `url`, if it is one of a public website; nothing otherwise.
    void fetchPicture(const QUrl& url, const std::function<void(const QByteArray&)>& done);

    QQmlEngine& m_engine;
    // What yt-dlp may run YouTube's code with, as runtimeArguments() takes it; empty for none.
    [[nodiscard]] QString runtime() const;

    QVariantMap m_found;
    bool m_oldDownloader = false; // Its yt-dlp knows nothing of runtimes.
    QPointer<QProcess> m_lookUp;
    std::unique_ptr<QNetworkAccessManager> m_network; // Made for the first picture.
    MediaJobs m_jobs;
    VideoEditor m_editor;
    QPointer<QQuickWindow> m_window;
    QString m_page = QStringLiteral("tools");
    QString m_tool = QStringLiteral("compress");
    QList<core::MediaFile> m_files;
};

} // namespace daylayer::app
