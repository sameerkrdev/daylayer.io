// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/media.h"

#include "core/media/downloads.h"
#include "core/web/site_rules.h"
#include "launcher/launch.h"
#include "media/pictures.h"
#include "platform/linux/portal.h"
#include "program_job.h"

#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QLocale>
#include <QMimeDatabase>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QVersionNumber>

#include <algorithm>
#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

const core::MediaTool& toolOf(const QString& id) {
    const QList<core::MediaTool>& all = core::mediaTools();
    const auto found = std::ranges::find(all, id, &core::MediaTool::id);
    return found == all.end() ? all.constFirst() : *found;
}

QString problemText(const QString& problem) {
    if (problem == u"time") {
        return Media::tr("The end has to come after the start, and both inside the file. Write "
                         "times as 1:30 or 90.");
    }
    if (problem == u"size") {
        return Media::tr("It cannot be made that small.");
    }
    if (problem == u"sound") {
        return Media::tr("It has no sound.");
    }
    if (problem == u"subtitles") {
        return Media::tr("It has no subtitles inside.");
    }
    return Media::tr("Paste a web address that starts with https://.");
}

} // namespace

Media::Media(QQmlEngine& engine, QObject* parent)
    : QObject(parent), m_engine(engine), m_editor(m_jobs) {
    connect(&m_jobs, &MediaJobs::changed, this, &Media::jobsChanged);
}

Media::~Media() = default;

void Media::open(const QString& page, const QString& tool, const QStringList& paths,
                 const QString& activationToken) {
    if (!tool.isEmpty()) {
        setTool(tool);
    }
    setPage(page);
    if (!paths.isEmpty()) {
        QList<QUrl> urls;
        for (const QString& path : paths) {
            urls << QUrl::fromLocalFile(path);
        }
        if (page == u"editor") {
            m_editor.bring(urls, {{u"kind"_s, u"end"_s}});
        } else {
            toTools(paths.constFirst()); // Finds a tool for them.
            addFiles(urls);
        }
    }
    if (m_window.isNull()) {
        QQmlComponent component(&m_engine, "Daylayer", "MediaWindow");
        QObject* object =
            component.createWithInitialProperties({{u"backend"_s, QVariant::fromValue(this)}});
        m_window = qobject_cast<QQuickWindow*>(object);
        if (m_window.isNull()) {
            qWarning().noquote() << "Could not load the media window:" << component.errorString();
            delete object;
            return;
        }
        // Built on demand and unloaded on close. Jobs that run go on.
        connect(m_window, &QQuickWindow::closing, this, [this] {
            m_editor.pause();
            m_window->deleteLater();
            m_window = nullptr;
        });
    }
    if (!activationToken.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toUtf8());
    }
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
}

void Media::setPage(const QString& page) {
    m_page = page == u"editor" ? page : u"tools"_s;
    if (m_page == u"editor") {
        m_editor.open();
    } else {
        m_editor.pause();
    }
    emit pageChanged();
}

void Media::setTool(const QString& tool) {
    if (tool == m_tool) {
        return;
    }
    m_tool = toolOf(tool).id;
    // Files that the other tool cannot use would only fail.
    m_files.removeIf([this](const core::MediaFile& file) { return !suits(file.path); });
    emit pageChanged();
    emit filesChanged();
}

QString Media::missing() const {
    const QString takes = toolOf(m_tool).takes;
    QStringList programs;
    if (m_tool == u"download") {
        programs = {u"yt-dlp"_s, u"ffmpeg"_s};
    } else if (m_tool == u"pdf-compress") {
        programs = {u"gs"_s};
    } else if (takes == u"pdf") {
        programs = {u"pdfunite"_s};
    } else if (takes != u"image") {
        programs = {u"ffmpeg"_s, u"ffprobe"_s};
    }
    programs.removeIf(
        [](const QString& program) { return !QStandardPaths::findExecutable(program).isEmpty(); });
    return programs.join(u", "_s);
}

QString Media::kindOf(const QString& path) {
    if (QFileInfo(path).isDir()) {
        return {};
    }
    const QString type = QMimeDatabase().mimeTypeForFile(path).name();
    if (type == u"image/gif" || type.startsWith(u"video/")) {
        return u"video"_s;
    }
    if (type.startsWith(u"image/")) {
        return u"image"_s;
    }
    if (type.startsWith(u"audio/")) {
        return u"sound"_s;
    }
    return type == u"application/pdf" ? u"pdf"_s : QString();
}

bool Media::suits(const QString& path) const {
    const QString takes = toolOf(m_tool).takes;
    const QString kind = kindOf(path);
    return kind == takes || (takes == u"sound" && kind == u"video") ||
           (takes == u"image" && path.endsWith(u".gif", Qt::CaseInsensitive));
}

QVariantList Media::files() const {
    QVariantList result;
    for (const core::MediaFile& file : m_files) {
        QStringList details;
        if (file.info.seconds > 0) {
            const int seconds = static_cast<int>(file.info.seconds);
            details << u"%1:%2"_s.arg(seconds / 60).arg(seconds % 60, 2, 10, u'0');
        }
        if (!file.info.size.isEmpty()) {
            details << u"%1 × %2"_s.arg(file.info.size.width()).arg(file.info.size.height());
        }
        details << QLocale().formattedDataSize(QFileInfo(file.path).size());
        result << QVariantMap{{u"path"_s, file.path},
                              {u"name"_s, QFileInfo(file.path).fileName()},
                              {u"details"_s, details.join(u" · "_s)}};
    }
    return result;
}

void Media::chooseFiles() {
    platform::chooseFiles(this, tr("Choose files"),
                          [this](const QList<QUrl>& urls) { addFiles(urls); });
}

void Media::addFiles(const QList<QUrl>& urls) {
    for (const QUrl& url : urls) {
        if (url.isLocalFile()) {
            add(url.toLocalFile());
        }
    }
}

void Media::add(const QString& path) {
    if (!suits(path) || std::ranges::find(m_files, path, &core::MediaFile::path) != m_files.end()) {
        return;
    }
    core::MediaFile file{.path = path, .info = {}};
    const QString kind = kindOf(path);
    if (kind == u"image") {
        file.info.size = QImageReader(path).size();
    }
    m_files << file;
    emit filesChanged();
    if (kind != u"video" && kind != u"sound") {
        return;
    }
    runProgram({.command = QStringList{u"ffprobe"_s} + core::probeArguments(path), .input = {}},
               this, [this, path](const ProgramResult& result) {
                   const auto found = std::ranges::find(m_files, path, &core::MediaFile::path);
                   if (found != m_files.end()) {
                       found->info = core::mediaInfo(result.output);
                       emit filesChanged();
                   }
               });
}

void Media::removeFile(int index) {
    if (index >= 0 && index < m_files.size()) {
        m_files.removeAt(index);
        emit filesChanged();
    }
}

QString Media::freeTarget(const QString& folder, const QString& base, const QString& ending) const {
    QString path = folder + u'/' + base + ending;
    for (int number = 2; QFileInfo::exists(path) || m_jobs.takes(path); ++number) {
        path = u"%1/%2 %3%4"_s.arg(folder, base).arg(number).arg(ending);
    }
    return path;
}

QString Media::start(const QVariantMap& options) {
    const core::MediaTool& tool = toolOf(m_tool);
    if (const QString programs = missing(); !programs.isEmpty()) {
        return tr("Install %1 first.").arg(programs);
    }
    if (tool.takes != u"link" && m_files.isEmpty()) {
        return tr("Add a file first.");
    }
    if (tool.joins && tool.id != u"image-pdf" && m_files.size() < 2) {
        return tr("Add two files or more.");
    }
    const bool measured = std::ranges::all_of(m_files, [&tool](const core::MediaFile& file) {
        return tool.takes == u"image" || tool.takes == u"pdf" || file.info.video || file.info.audio;
    });
    if (!measured) {
        return tr("A file is still being read, or cannot be read.");
    }
    QString problem;
    if (tool.joins || tool.takes == u"link") {
        startOne(m_files, options, problem);
    } else {
        for (const core::MediaFile& file : std::as_const(m_files)) {
            startOne({file}, options, problem);
        }
    }
    return problem;
}

void Media::startOne(const QList<core::MediaFile>& files, const QVariantMap& options,
                     QString& problem) {
    MediaJobs::Job job{
        .title = {}, .command = {}, .work = {}, .target = {}, .keeps = {}, .done = {}};
    if (m_tool == u"download") {
        const QString folder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        QDir().mkpath(folder);
        job.command = core::mediaCommand(m_tool, {}, options, folder + u'/');
        const QString title = m_found.value(u"title"_s).toString();
        job.title =
            title.isEmpty() ? QUrl(options.value(u"link"_s).toString().trimmed()).host() : title;
    } else {
        const QString first = files.constFirst().path;
        const QFileInfo info(first);
        // Beside the file; in Downloads if nothing can be written there.
        const QString folder =
            QFileInfo(info.path()).isWritable()
                ? info.path()
                : QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        const QString ending = core::mediaEnding(m_tool, options, first);
        job.target = freeTarget(folder, info.completeBaseName(), ending);
        job.title = info.fileName();
        QString made = job.target;
        if (m_tool == u"pdf-split" || m_tool == u"pdf-images") { // A folder with its pages.
            job.target = freeTarget(folder, info.completeBaseName() + tr(" pages"), {});
            made = job.target + tr("/page-");
        }
        if (m_tool == u"image") {
            job.work = [first, options, target = job.target] {
                return savePicture(first, options, target);
            };
        } else if (m_tool == u"image-pdf") {
            QStringList paths;
            for (const core::MediaFile& file : files) {
                paths << file.path;
            }
            job.work = [paths, target = job.target] { return savePdf(paths, target); };
        } else {
            job.command = core::mediaCommand(m_tool, files, options, made);
        }
        if (made != job.target && job.command.problem.isEmpty()) {
            QDir().mkpath(job.target);
        }
    }
    if (!job.command.problem.isEmpty()) {
        problem = problemText(job.command.problem);
        if (files.size() == 1) {
            problem = job.title + u": "_s + problem;
        }
        return;
    }
    job.done = [this](const QString& path) {
        if (m_window.isNull()) { // Nobody sees the list.
            launch::notify(tr("Finished"), path);
        }
    };
    m_jobs.add(job);
}

QString Media::runtime() const {
    if (m_oldDownloader) {
        return {};
    }
    // Node is often only there for a terminal.
    QStringList places{QDir::homePath() + u"/.deno/bin"_s, QDir::homePath() + u"/.bun/bin"_s};
    const QDir nvm(QDir::homePath() + u"/.nvm/versions/node"_s);
    const QStringList versions = nvm.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    const auto newest = std::ranges::max_element(versions, {}, [](const QString& version) {
        return QVersionNumber::fromString(QStringView(version).sliced(version.startsWith(u'v')));
    });
    if (newest != versions.end()) {
        places << nvm.filePath(*newest + u"/bin"_s);
    }
    for (const QString& name : {u"deno"_s, u"node"_s, u"bun"_s}) {
        QString path = QStandardPaths::findExecutable(name);
        if (path.isEmpty()) {
            path = QStandardPaths::findExecutable(name, places);
        }
        if (!path.isEmpty()) {
            return name + u':' + path;
        }
    }
    return {};
}

void Media::lookUp(const QString& link) {
    if (m_lookUp != nullptr) { // The answer to an earlier one is not wanted any more.
        m_lookUp->disconnect(this);
        delete m_lookUp;
    }
    m_found.clear();
    const QUrl url = core::downloadLink(link);
    if (url.isEmpty()) {
        m_found = {{u"problem"_s, problemText(u"link"_s)}};
        emit foundChanged();
        return;
    }
    m_lookUp = runProgram(
        {.command = QStringList{u"yt-dlp"_s} + core::downloadInfoArguments(url, runtime()),
         .input = {}},
        this, [this, link = url.toString(QUrl::FullyEncoded)](const ProgramResult& result) {
            m_lookUp = nullptr;
            // One from before the end of 2025.
            if (!m_oldDownloader && result.error.contains("no such option")) {
                m_oldDownloader = true;
                lookUp(link);
                return;
            }
            const core::DownloadInfo info = core::downloadInfo(result.output);
            if (info.videos.isEmpty() && info.silent.isEmpty() && info.sounds.isEmpty()) {
                const QString why =
                    QString::fromUtf8(result.error).trimmed().section(u'\n', -1).left(400);
                m_found = {
                    {u"problem"_s, why.isEmpty() ? tr("Found nothing to download there.") : why}};
                emit foundChanged();
                return;
            }
            const auto list = [](const QList<core::DownloadChoice>& choices) {
                QVariantList rows;
                for (const core::DownloadChoice& choice : choices) {
                    rows << QVariantMap{
                        {u"name"_s, choice.name},
                        {u"kind"_s, choice.kind},
                        {u"size"_s, choice.bytes > 0 ? QLocale().formattedDataSize(choice.bytes, 1)
                                                     : QString()},
                        {u"format"_s, choice.format},
                        {u"url"_s, choice.picture.toString()}};
                }
                return rows;
            };
            m_found = {{u"link"_s, link},
                       {u"title"_s, info.title},
                       {u"who"_s, info.who},
                       {u"site"_s, info.site},
                       {u"seconds"_s, info.seconds},
                       {u"height"_s, info.height},
                       {u"picture"_s, QString()},
                       {u"subtitles"_s, info.subtitles},
                       {u"videos"_s, list(info.videos)},
                       {u"silent"_s, list(info.silent)},
                       {u"sounds"_s, list(info.sounds)},
                       {u"pictures"_s, list(info.pictures)}};
            emit foundChanged();
            fetchPicture(info.picture, [this, link](const QByteArray& bytes) {
                if (m_found.value(u"link"_s) != link) {
                    return;
                }
                const QImage image = QImage::fromData(bytes);
                if (image.isNull()) {
                    return;
                }
                constexpr int kWidth = 480;
                QByteArray png;
                QBuffer buffer(&png);
                buffer.open(QIODevice::WriteOnly);
                image.scaledToWidth(kWidth, Qt::SmoothTransformation).save(&buffer, "PNG");
                m_found[u"picture"_s] =
                    u"data:image/png;base64,"_s + QString::fromLatin1(png.toBase64());
                emit foundChanged();
            });
        });
    emit foundChanged();
}

void Media::fetchPicture(const QUrl& url, const std::function<void(const QByteArray&)>& done) {
    if (!core::mayFetch(url)) {
        done({});
        return;
    }
    if (m_network == nullptr) {
        m_network = std::make_unique<QNetworkAccessManager>();
    }
    QNetworkRequest request(url);
    // Not to another place than the site named.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::SameOriginRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(std::chrono::seconds(20));
    QNetworkReply* reply = m_network->get(request);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 got) {
        constexpr qint64 kMost = 30'000'000;
        if (got > kMost) {
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        done(reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray());
    });
}

QString Media::download(const QString& format, bool subtitles) {
    if (const QString programs = missing(); !programs.isEmpty()) {
        return tr("Install %1 first.").arg(programs);
    }
    QVariantMap options{{u"link"_s, m_found.value(u"link"_s)},
                        {u"subtitles"_s, subtitles},
                        {u"runtime"_s, runtime()}};
    options.insert(format == u"sound" ? u"what"_s : u"format"_s, format);
    QString problem;
    startOne({}, options, problem);
    return problem;
}

void Media::savePictureFrom(const QString& url) {
    fetchPicture(QUrl(url), [this](const QByteArray& bytes) {
        QBuffer buffer;
        buffer.setData(bytes);
        buffer.open(QIODevice::ReadOnly);
        const QByteArray type = QImageReader::imageFormat(&buffer);
        QString name = m_found.value(u"title"_s).toString().left(100);
        static const QRegularExpression odd(u"[/\\\\\\x00-\\x1f]"_s);
        name = name.replace(odd, u"_"_s).trimmed();
        while (name.startsWith(u'.')) { // Neither hidden nor "..".
            name.removeFirst();
        }
        const QString folder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        QDir().mkpath(folder);
        const QString target =
            freeTarget(folder, name.isEmpty() ? tr("Picture") : name,
                       u'.' + (type == "jpeg" ? u"jpg"_s : QString::fromLatin1(type)));
        const MediaJobs::Job job{.title = QFileInfo(target).fileName(),
                                 .command = {},
                                 .work =
                                     [bytes, type, target] {
                                         if (type.isEmpty()) {
                                             return tr("Could not get the picture.");
                                         }
                                         QFile file(target);
                                         return file.open(QIODevice::NewOnly) &&
                                                        file.write(bytes) == bytes.size()
                                                    ? QString()
                                                    : file.errorString();
                                     },
                                 .target = target,
                                 .keeps = {},
                                 .done = {}};
        m_jobs.add(job);
    });
}

void Media::openFile(const QString& path) {
    (void)launch::open(QUrl::fromLocalFile(path));
}

void Media::showInFolder(const QString& path) {
    (void)launch::showInFolder(path);
}

void Media::toTools(const QString& path) {
    // To a tool that takes it, if the chosen one does not.
    if (!suits(path)) {
        const QString kind = kindOf(path);
        const QList<core::MediaTool>& all = core::mediaTools();
        const auto found = std::ranges::find(all, kind, &core::MediaTool::takes);
        if (found == all.end()) {
            return;
        }
        setTool(found->id);
    }
    m_files.clear();
    add(path);
    setPage(u"tools"_s);
}

void Media::toEditor(const QString& path) {
    setPage(u"editor"_s);
    m_editor.bring({QUrl::fromLocalFile(path)}, {{u"kind"_s, u"end"_s}});
}

} // namespace daylayer::app
