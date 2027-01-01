// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/media/downloads.h"
#include "media/clip_previews.h"
#include "media/file_preview.h"
#include "media/media_jobs.h"
#include "media/video_editor.h"

#include <QHash>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QStandardPaths>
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

// The media apps (MED, DWN, REC-012; ADR 0043): the file tools for videos, sounds, pictures and
// PDFs, the video downloader and the video editor, each with a window of its own. What one made
// goes on to another with one click. FFmpeg, yt-dlp, Poppler and Ghostscript do the work, each only
// if it is installed. Only a download uses the network, when the user starts it.
class Media : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(MediaBackend)
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(daylayer::app::VideoEditor* editor READ editor CONSTANT)
    // The file tools: the chosen one, empty for none yet, and those that fit the chosen file.
    Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY toolChanged)
    Q_PROPERTY(QStringList fitting READ fitting NOTIFY filesChanged)
    // The files to work on: {path, name, details, kind, seconds, width, height}.
    Q_PROPERTY(QVariantList files READ files NOTIFY filesChanged)
    Q_PROPERTY(int current READ current WRITE setCurrent NOTIFY filesChanged)
    Q_PROPERTY(daylayer::app::FilePreview* preview READ preview CONSTANT)
    Q_PROPERTY(daylayer::app::ClipPreviews* previews READ previews CONSTANT)
    Q_PROPERTY(QVariantList jobs READ jobs NOTIFY jobsChanged)
    // What the chosen tool or the downloader needs and is not installed; empty if all is there.
    Q_PROPERTY(QString missing READ missing NOTIFY toolChanged)
    Q_PROPERTY(QString downloaderMissing READ downloaderMissing NOTIFY foundChanged)
    // The last downloads whose files are still there: {path, title, details, picture, seconds}.
    // Whether gallery-dl is there, for posts with pictures.
    Q_PROPERTY(bool picturesToo READ picturesToo NOTIFY foundChanged)
    Q_PROPERTY(QVariantList saved READ saved NOTIFY savedChanged)
    // What is behind the web address, once lookUp() found it: {link, title, who, site, seconds,
    // height, picture, subtitles, videos, silent, sounds, pictures}, each choice as {name, kind,
    // size, format, url}. Empty before; {problem} if there is nothing.
    Q_PROPERTY(QVariantMap found READ found NOTIFY foundChanged)
    Q_PROPERTY(bool looking READ looking NOTIFY foundChanged)

public:
    explicit Media(QQmlEngine& engine, QObject* parent = nullptr);
    ~Media() override;
    Q_DISABLE_COPY_MOVE(Media)

    // Opens the window of a page, "tools", "download" or "editor", or brings it to the front. An
    // empty tool leaves the one that was chosen.
    void open(const QString& page, const QString& tool, const QStringList& paths,
              const QString& activationToken);

    [[nodiscard]] VideoEditor* editor() { return &m_editor; }
    [[nodiscard]] QString tool() const { return m_tool; }
    void setTool(const QString& tool);
    [[nodiscard]] QStringList fitting() const;
    [[nodiscard]] QVariantList files() const;
    [[nodiscard]] int current() const { return m_current; }
    void setCurrent(int index);
    [[nodiscard]] FilePreview* preview() { return &m_preview; }
    [[nodiscard]] ClipPreviews* previews() { return &m_previews; }
    [[nodiscard]] QVariantList jobs() const { return m_jobs.list(); }
    [[nodiscard]] QString missing() const { return missingFor(m_tool); }
    [[nodiscard]] static QString downloaderMissing() {
        return missingFor(QStringLiteral("download"));
    }
    [[nodiscard]] static bool picturesToo() {
        return !QStandardPaths::findExecutable(QStringLiteral("gallery-dl")).isEmpty();
    }
    [[nodiscard]] QVariantList saved() const;
    [[nodiscard]] QVariantMap found() const { return m_found; }
    [[nodiscard]] bool looking() const { return m_lookUp != nullptr; }

    Q_INVOKABLE void chooseFiles();
    Q_INVOKABLE void addFiles(const QList<QUrl>& urls);
    Q_INVOKABLE void removeFile(int index);
    // Back to the list of all tools, without files.
    Q_INVOKABLE void startOver();
    // Works on the chosen file, or on all that suit the tool; a message for the user if it cannot.
    Q_INVOKABLE QString start(const QVariantMap& options, bool all);
    // The web address in the clipboard, if there is nothing else. Only read when the user opens
    // or comes back to the downloader, and never looked up by itself.
    Q_INVOKABLE [[nodiscard]] static QString copiedLink();
    // Asks yt-dlp what there is at `link`, then gallery-dl if it knows of nothing. Goes online, so
    // only when the user asks for it. `how` is empty, "list" for the whole playlist that the
    // address of a video names as well, or "pictures" for gallery-dl at once.
    Q_INVOKABLE void lookUp(const QString& link, const QString& how = {});
    // Saves those of `found.items` at these places, into a folder of their own. `what` is a
    // height, "best" or "sound"; pictures come as they are.
    Q_INVOKABLE QString downloadItems(const QList<int>& chosen, const QString& what);
    // The small picture of one item as a data: address; empty until itemPictureReady().
    Q_INVOKABLE QString itemPicture(int index);
    // The browsers on this computer whose sign-in can be used, as {value, label}.
    Q_INVOKABLE [[nodiscard]] static QVariantList browsers();
    // Saves one choice of `found`; a message for the user if it cannot. "sound" makes an MP3.
    // `name` is what the user chose, such as "1080p".
    Q_INVOKABLE QString download(const QString& format, bool subtitles, const QString& name);
    Q_INVOKABLE void savePictureFrom(const QString& url);
    Q_INVOKABLE void stop(int job) { m_jobs.stop(job); }
    Q_INVOKABLE void clearJobs() { m_jobs.clear(false); }
    Q_INVOKABLE void clearDownloads(); // The list, not the files.
    Q_INVOKABLE static void openDownloads();

    // What to do with a file that was made.
    Q_INVOKABLE static void openFile(const QString& path);
    Q_INVOKABLE static void showInFolder(const QString& path);
    // For its small picture in a list.
    Q_INVOKABLE void addCover(const QString& path);
    Q_INVOKABLE void toTools(const QString& path);
    Q_INVOKABLE void toEditor(const QString& path);
    void openProject(const QString& path); // One of VideoEditor::projects().
    // Opens the downloader, which looks at once for what is at `link`, if there is one.
    Q_INVOKABLE void toDownloader(const QString& link);
    // "video", "image", "sound", "pdf", or empty for another file or a folder.
    Q_INVOKABLE static QString kindOf(const QString& path);

signals:
    void toolChanged();
    void savedChanged();
    void filesChanged();
    void jobsChanged();
    void foundChanged();
    void itemPictureReady(int index, const QString& picture);

private:
    void add(const QString& path);
    void showWindow(const QString& page, const QString& activationToken);
    [[nodiscard]] static QString missingFor(const QString& tool);
    void showCurrent();
    void keep(const QVariantMap& download); // At the top of the saved ones.
    [[nodiscard]] QString freeTarget(const QString& folder, const QString& base,
                                     const QString& ending) const;
    void startOne(const QList<core::MediaFile>& files, const QVariantMap& options,
                  QString& problem);
    // The picture of what was found, small, as a data: address.
    [[nodiscard]] QString smallPicture() const;
    void addDownload(MediaJobs::Job job, const QString& name);

    // The picture at `url`, if it is one of a public website; nothing otherwise.
    void fetchPicture(const QUrl& url, const std::function<void(const QByteArray&)>& done);

    QQmlEngine& m_engine;
    // What yt-dlp may run YouTube's code with, as runtimeArguments() takes it; empty for none.
    [[nodiscard]] QString runtime() const;
    void lookUpPictures(const QUrl& url, const QString& why);
    // Shows what was found; false if that is nothing.
    bool showFound(const QUrl& url, const core::DownloadInfo& info, bool gallery);

    QVariantMap m_found;
    QImage m_foundPicture;
    QList<core::DownloadItem> m_items;  // Of m_found.
    QHash<int, QString> m_itemPictures; // Empty while one is fetched, or if there is none.
    QVariantList m_saved;
    bool m_oldDownloader = false; // Its yt-dlp knows nothing of runtimes.
    QPointer<QProcess> m_lookUp;
    std::unique_ptr<QNetworkAccessManager> m_network; // Made for the first picture.
    MediaJobs m_jobs;
    VideoEditor m_editor;
    ClipPreviews m_previews;
    FilePreview m_preview;
    QHash<QString, QPointer<QQuickWindow>> m_windows; // By page.
    QString m_tool;
    QList<core::MediaFile> m_files;
    int m_current = -1;
};

} // namespace daylayer::app
