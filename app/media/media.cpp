// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/media.h"

#include "app_identity.h"
#include "core/media/downloads.h"
#include "core/web/site_rules.h"
#include "launcher/launch.h"
#include "media/pictures.h"
#include "platform/linux/portal.h"
#include "program_job.h"

#include <QBuffer>
#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QMimeData>
#include <QMimeDatabase>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSaveFile>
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

bool suits(const core::MediaTool& tool, const QString& path) {
    const QString kind = Media::kindOf(path);
    return kind == tool.takes || (tool.takes == u"sound" && kind == u"video") ||
           (tool.takes == u"image" && path.endsWith(u".gif", Qt::CaseInsensitive));
}

QString savedFile() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           u"/daylayer/downloads.json"_s;
}

QString dataAddress(const QImage& image, const char* format, const QString& type) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, format);
    return u"data:image/%1;base64,%2"_s.arg(type, QString::fromLatin1(bytes.toBase64()));
}

} // namespace

Media::Media(QQmlEngine& engine, QObject* parent)
    : QObject(parent), m_engine(engine), m_editor(m_jobs) {
    connect(&m_jobs, &MediaJobs::changed, this, &Media::jobsChanged);
    QFile file(savedFile());
    if (file.open(QIODevice::ReadOnly)) {
        m_saved = QJsonDocument::fromJson(file.readAll()).array().toVariantList();
    }
}

Media::~Media() = default;

void Media::open(const QString& page, const QString& tool, const QStringList& paths,
                 const QString& activationToken) {
    if (!tool.isEmpty()) {
        setTool(tool);
    }
    QList<QUrl> urls;
    for (const QString& path : paths) {
        urls << QUrl::fromLocalFile(path);
    }
    if (page == u"editor") {
        m_editor.open();
        if (!urls.isEmpty()) {
            m_editor.bring(urls, {{u"kind"_s, u"end"_s}});
        }
    } else if (page == u"tools" && !urls.isEmpty()) {
        startOver();
        if (!tool.isEmpty()) {
            setTool(tool);
        }
        addFiles(urls);
    }
    showWindow(page, activationToken);
}

void Media::showWindow(const QString& page, const QString& activationToken) {
    static const QHash<QString, QString> names{{u"editor"_s, u"VideoEditor"_s},
                                               {u"download"_s, u"Downloader"_s}};
    const AppIdentity identity(names.value(page, u"FileTools"_s));
    QPointer<QQuickWindow>& window = m_windows[page];
    if (window.isNull()) {
        QQmlComponent component(&m_engine, "Daylayer", "MediaWindow");
        QObject* object = component.createWithInitialProperties(
            {{u"backend"_s, QVariant::fromValue(this)}, {u"page"_s, page}});
        window = qobject_cast<QQuickWindow*>(object);
        if (window.isNull()) {
            qWarning().noquote() << "Could not load the media window:" << component.errorString();
            delete object;
            return;
        }
        // Built on demand and unloaded on close. Jobs that run go on.
        connect(window, &QQuickWindow::closing, this, [this, page] {
            if (page == u"editor") {
                m_editor.pause();
            } else if (page == u"tools") {
                startOver();
            }
            m_windows.take(page)->deleteLater();
        });
    }
    if (!activationToken.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toUtf8());
    }
    window->show();
    window->raise();
    window->requestActivate();
}

void Media::setTool(const QString& tool) {
    if (tool == m_tool) {
        return;
    }
    m_tool = tool.isEmpty() ? QString() : toolOf(tool).id;
    emit toolChanged();
}

QStringList Media::fitting() const {
    QStringList result;
    if (m_current >= 0) {
        for (const core::MediaTool& tool : core::mediaTools()) {
            if (suits(tool, m_files.at(m_current).path)) {
                result << tool.id;
            }
        }
    }
    return result;
}

void Media::setCurrent(int index) {
    if (index == m_current || index < 0 || index >= m_files.size()) {
        return;
    }
    m_current = index;
    showCurrent();
}

void Media::showCurrent() {
    const core::MediaFile file = m_files.value(m_current);
    if (const QStringList tools = fitting(); !tools.isEmpty() && !tools.contains(m_tool)) {
        setTool(tools.constFirst());
    }
    m_preview.show(file, kindOf(file.path));
    emit filesChanged();
}

void Media::startOver() {
    for (const core::MediaFile& file : std::as_const(m_files)) {
        m_previews.forget(file.path);
    }
    m_files.clear();
    m_current = -1;
    setTool({});
    showCurrent();
}

QString Media::missingFor(const QString& tool) {
    if (tool.isEmpty()) {
        return {};
    }
    const QString takes = toolOf(tool).takes;
    QStringList programs;
    if (tool == u"download") {
        programs = {u"yt-dlp"_s, u"ffmpeg"_s};
    } else if (tool == u"pdf-compress") {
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
        details << sizeText(QFileInfo(file.path).size());
        result << QVariantMap{{u"path"_s, file.path},
                              {u"name"_s, QFileInfo(file.path).fileName()},
                              {u"details"_s, details.join(u", "_s)},
                              {u"kind"_s, kindOf(file.path)},
                              {u"seconds"_s, file.info.seconds},
                              {u"width"_s, file.info.size.width()},
                              {u"height"_s, file.info.size.height()}};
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
    const QString kind = kindOf(path);
    if (kind.isEmpty() ||
        std::ranges::find(m_files, path, &core::MediaFile::path) != m_files.end()) {
        return;
    }
    core::MediaFile file{.path = path, .info = {}};
    if (kind == u"image") {
        file.info.size = QImageReader(path).size();
    }
    m_files << file;
    m_previews.forget(path); // As it may have been in the list of what was made.
    if (m_current < 0) {
        m_current = 0;
        showCurrent();
    } else {
        emit filesChanged();
    }
    if (kind == u"image" || kind == u"pdf") {
        m_previews.add(path, kind, 0, false);
        return;
    }
    runProgram({.command = QStringList{u"ffprobe"_s} + core::probeArguments(path), .input = {}},
               this, [this, path, kind](const ProgramResult& result) {
                   const auto found = std::ranges::find(m_files, path, &core::MediaFile::path);
                   if (found == m_files.end()) {
                       return;
                   }
                   found->info = core::mediaInfo(result.output);
                   m_previews.add(path, found->info.video ? u"video"_s : kind, found->info.seconds,
                                  found->info.audio);
                   if (found - m_files.begin() == m_current) {
                       showCurrent();
                   } else {
                       emit filesChanged();
                   }
               });
}

void Media::addCover(const QString& path) {
    if (m_previews.find(path) == nullptr) {
        m_previews.add(path, kindOf(path), 0, false);
    }
}

void Media::removeFile(int index) {
    if (index < 0 || index >= m_files.size()) {
        return;
    }
    if (m_files.size() == 1) {
        startOver();
        return;
    }
    m_previews.forget(m_files.at(index).path);
    m_files.removeAt(index);
    const bool shown = index == m_current;
    if (index < m_current || m_current >= m_files.size()) {
        --m_current;
    }
    if (shown) {
        showCurrent();
    } else {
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

QString Media::start(const QVariantMap& options, bool all) {
    const core::MediaTool& tool = toolOf(m_tool);
    QList<core::MediaFile> files = m_files;
    if (!all && !tool.joins && m_current >= 0) {
        files = {m_files.at(m_current)};
    }
    files.removeIf([&tool](const core::MediaFile& file) { return !suits(tool, file.path); });
    if (const QString programs = missing(); !programs.isEmpty()) {
        return tr("Install %1 first.").arg(programs);
    }
    if (files.isEmpty()) {
        return tr("Add a file first.");
    }
    if (tool.joins && tool.id != u"image-pdf" && files.size() < 2) {
        return tr("Add two files or more.");
    }
    const bool measured = std::ranges::all_of(files, [&tool](const core::MediaFile& file) {
        return tool.takes == u"image" || tool.takes == u"pdf" || file.info.video || file.info.audio;
    });
    if (!measured) {
        return tr("A file is still being read, or cannot be read.");
    }
    QString problem;
    if (tool.joins) {
        startOne(files, options, problem);
    } else {
        for (const core::MediaFile& file : std::as_const(files)) {
            startOne({file}, options, problem);
        }
    }
    return problem;
}

void Media::startOne(const QList<core::MediaFile>& files, const QVariantMap& options,
                     QString& problem) {
    MediaJobs::Job job;
    for (const core::MediaFile& file : files) {
        job.before += QFileInfo(file.path).size();
    }
    const QString first = files.constFirst().path;
    const QFileInfo info(first);
    // Beside the file; in Downloads if nothing can be written there.
    const QString folder = QFileInfo(info.path()).isWritable()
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
    if (!job.command.problem.isEmpty()) {
        problem = problemText(job.command.problem);
        if (files.size() == 1) {
            problem = job.title + u": "_s + problem;
        }
        return;
    }
    job.done = [this](const QString& path) {
        if (!m_windows.contains(u"tools"_s)) { // Nobody sees the list.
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
    m_foundPicture = {};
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
                    rows << QVariantMap{{u"name"_s, choice.name},
                                        {u"kind"_s, choice.kind},
                                        {u"size"_s, sizeText(choice.bytes)},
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
                m_foundPicture = image.scaledToWidth(kWidth, Qt::SmoothTransformation);
                m_found[u"picture"_s] = dataAddress(m_foundPicture, "PNG", u"png"_s);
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

QString Media::download(const QString& format, bool subtitles, const QString& name) {
    if (const QString programs = downloaderMissing(); !programs.isEmpty()) {
        return tr("Install %1 first.").arg(programs);
    }
    QVariantMap options{{u"link"_s, m_found.value(u"link"_s)},
                        {u"subtitles"_s, subtitles},
                        {u"runtime"_s, runtime()}};
    options.insert(format == u"sound" ? u"what"_s : u"format"_s, format);
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    QDir().mkpath(folder);
    MediaJobs::Job job;
    job.command = core::mediaCommand(u"download"_s, {}, options, folder + u'/');
    if (!job.command.problem.isEmpty()) {
        return problemText(job.command.problem);
    }
    job.title = m_found.value(u"title"_s).toString();
    if (job.title.isEmpty()) {
        job.title = QUrl(m_found.value(u"link"_s).toString()).host();
    }
    addDownload(job, name);
    return {};
}

QString Media::smallPicture() const {
    constexpr int kWidth = 320;
    return m_foundPicture.isNull()
               ? QString()
               : dataAddress(m_foundPicture.scaledToWidth(kWidth, Qt::SmoothTransformation), "JPEG",
                             u"jpeg"_s);
}

void Media::addDownload(MediaJobs::Job job, const QString& name) {
    job.download = true;
    job.picture = smallPicture();
    const auto id = std::make_shared<int>(0);
    job.done = [this, id, name, title = job.title, picture = job.picture,
                seconds = m_found.value(u"seconds"_s)](const QString& path) {
        m_jobs.forget(*id);
        keep({{u"path"_s, path},
              {u"title"_s, title},
              {u"name"_s, name},
              {u"picture"_s, picture},
              {u"seconds"_s, seconds}});
        if (!m_windows.contains(u"download"_s)) { // Nobody sees the list.
            launch::notify(tr("Saved"), path);
        }
    };
    *id = m_jobs.add(job);
}

void Media::keep(const QVariantMap& download) {
    m_saved.removeIf([&download](const QVariant& other) {
        return other.toMap().value(u"path"_s) == download.value(u"path"_s);
    });
    m_saved.prepend(download);
    constexpr qsizetype kMost = 24;
    m_saved.resize(std::min(m_saved.size(), kMost));
    QDir().mkpath(QFileInfo(savedFile()).path());
    QSaveFile file(savedFile());
    if (file.open(QIODevice::WriteOnly)) {
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        file.write(QJsonDocument(QJsonArray::fromVariantList(m_saved)).toJson());
        file.commit();
    }
    emit savedChanged();
}

QVariantList Media::saved() const {
    QVariantList result;
    for (const QVariant& entry : m_saved) {
        QVariantMap map = entry.toMap();
        const QFileInfo file(map.value(u"path"_s).toString());
        if (file.isFile()) {
            QStringList details{map.value(u"name"_s).toString(), sizeText(file.size())};
            details.removeAll(QString());
            map.insert(u"details"_s, details.join(u", "_s));
            result << map;
        }
    }
    return result;
}

void Media::clearDownloads() {
    m_jobs.clear(true);
    m_saved.clear();
    QFile::remove(savedFile());
    emit savedChanged();
}

void Media::openDownloads() {
    (void)launch::open(
        QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)));
}

QString Media::copiedLink() {
    const QMimeData* copied = QGuiApplication::clipboard()->mimeData();
    if (copied == nullptr || !copied->hasText()) {
        return {};
    }
    constexpr qsizetype kMost = 2000;
    const QString text = copied->text().trimmed();
    const bool link = text.size() < kMost && !text.contains(u' ') && !text.contains(u'\n') &&
                      (text.startsWith(u"http://") || text.startsWith(u"https://"));
    return link ? core::downloadLink(text).toString() : QString();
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
        MediaJobs::Job job;
        job.title = QFileInfo(target).fileName();
        job.target = target;
        job.work = [bytes, type, target] {
            if (type.isEmpty()) {
                return tr("Could not get the picture.");
            }
            QFile file(target);
            return file.open(QIODevice::NewOnly) && file.write(bytes) == bytes.size()
                       ? QString()
                       : file.errorString();
        };
        addDownload(job, QString::fromLatin1(type).toUpper());
    });
}

void Media::openFile(const QString& path) {
    (void)launch::open(QUrl::fromLocalFile(path));
}

void Media::showInFolder(const QString& path) {
    (void)launch::showInFolder(path);
}

void Media::toTools(const QString& path) {
    open(u"tools"_s, {}, {path}, {});
}

void Media::toEditor(const QString& path) {
    open(u"editor"_s, {}, {path}, {});
}

} // namespace daylayer::app
