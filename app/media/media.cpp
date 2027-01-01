// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/media.h"

#include "app_identity.h"
#include "core/web/site_rules.h"
#include "launcher/launch.h"
#include "media/pictures.h"
#include "platform/linux/portal.h"
#include "preferences.h"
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
#include <QUrlQuery>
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

// What a website calls something, as the name of a file or folder.
QString fileName(QString title) {
    constexpr qsizetype kMost = 80; // A name may have 255 bytes, and a letter up to 3.
    static const QRegularExpression odd(u"[/\\\\\\x00-\\x1f]"_s);
    title = title.simplified().left(kMost).replace(odd, u"_"_s).trimmed();
    while (title.startsWith(u'.')) { // Neither hidden nor "..".
        title.removeFirst();
    }
    return title;
}

// What a program complained about last, without its colours.
QString lastLine(const QByteArray& error) {
    constexpr qsizetype kMost = 400;
    static const QRegularExpression colours(u"\\x1b\\[[0-9;]*m"_s);
    return QString::fromUtf8(error).remove(colours).trimmed().section(u'\n', -1).left(kMost);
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

// NOLINTNEXTLINE(misc-no-recursion): a folder adds its files, which are never folders.
void Media::add(const QString& path) {
    if (QFileInfo(path).isDir()) { // Such as a playlist that was saved.
        constexpr int kMost = 100;
        for (const QString& file : filesIn(path).mid(0, kMost)) {
            add(file);
        }
        return;
    }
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

void Media::lookUp(const QString& link, const QString& how) {
    if (m_lookUp != nullptr) { // The answer to an earlier one is not wanted any more.
        m_lookUp->disconnect(this);
        delete m_lookUp;
    }
    m_found.clear();
    m_foundPicture = {};
    m_items.clear();
    m_itemPictures.clear();
    const QUrl url = core::downloadLink(link);
    if (url.isEmpty()) {
        m_found = {{u"problem"_s, problemText(u"link"_s)}};
        emit foundChanged();
        return;
    }
    if (how == u"pictures") {
        lookUpPictures(url, {});
        return;
    }
    const core::DownloadPage page{.link = url,
                                  .runtime = runtime(),
                                  .browser = preferences::downloadBrowser(),
                                  .list = how == u"list"};
    m_lookUp = runProgram(
        {.command = QStringList{u"yt-dlp"_s} + core::downloadInfoArguments(page), .input = {}},
        this, [this, url, how](const ProgramResult& result) {
            m_lookUp = nullptr;
            // One from before the end of 2025.
            if (!m_oldDownloader && result.error.contains("no such option")) {
                m_oldDownloader = true;
                lookUp(url.toString(QUrl::FullyEncoded), how);
                return;
            }
            if (!showFound(url, core::downloadInfo(result.output), false)) {
                lookUpPictures(url, lastLine(result.error));
            }
        });
    emit foundChanged();
}

void Media::lookUpPictures(const QUrl& url, const QString& why) {
    if (QStandardPaths::findExecutable(u"gallery-dl"_s).isEmpty()) {
        m_found = {{u"problem"_s,
                    QString(why + u'\n' +
                            tr("Posts with pictures, stories and galleries need gallery-dl, which "
                               "is not installed. Settings has the command for it."))
                        .trimmed()}};
        emit foundChanged();
        return;
    }
    const core::DownloadPage page{
        .link = url, .runtime = {}, .browser = preferences::downloadBrowser()};
    m_lookUp = runProgram(
        {.command = QStringList{u"gallery-dl"_s} + core::galleryInfoArguments(page),
         .input = {},
         .limit = std::chrono::minutes(3)},
        this, [this, url, why](const ProgramResult& result) {
            m_lookUp = nullptr;
            if (showFound(url, core::galleryInfo(result.output), true)) {
                return;
            }
            const QString other = lastLine(result.error);
            QStringList says{why, other};
            says.removeAll(QString());
            m_found = {{u"problem"_s, says.isEmpty() ? tr("Found nothing to download there.")
                                                     : says.join(u'\n')}};
            emit foundChanged();
        });
    emit foundChanged();
}

bool Media::showFound(const QUrl& url, const core::DownloadInfo& info, bool gallery) {
    if (info.videos.isEmpty() && info.silent.isEmpty() && info.sounds.isEmpty() &&
        info.items.isEmpty()) {
        return false;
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
    QVariantList items;
    for (const core::DownloadItem& item : info.items) {
        items << QVariantMap{{u"name"_s, item.name},
                             {u"kind"_s, item.kind},
                             {u"seconds"_s, item.seconds},
                             {u"list"_s, item.list.toString(QUrl::FullyEncoded)}};
    }
    m_items = info.items;
    const QString link = url.toString(QUrl::FullyEncoded);
    m_found = {{u"link"_s, link},
               {u"title"_s, info.title.isEmpty() ? url.host() : info.title},
               {u"who"_s, info.who},
               {u"site"_s, info.site},
               {u"seconds"_s, info.seconds},
               {u"height"_s, info.height},
               {u"picture"_s, QString()},
               {u"subtitles"_s, info.subtitles},
               {u"videos"_s, list(info.videos)},
               {u"silent"_s, list(info.silent)},
               {u"sounds"_s, list(info.sounds)},
               {u"pictures"_s, list(info.pictures)},
               {u"items"_s, items},
               {u"gallery"_s, gallery},
               {u"more"_s, items.size() >= (gallery ? core::kMostPictures : core::kMostItems)},
               {u"inList"_s, items.isEmpty() && QUrlQuery(url).hasQueryItem(u"list"_s)}};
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
    return true;
}

QString Media::itemPicture(int index) {
    if (index < 0 || index >= m_items.size() || m_itemPictures.contains(index)) {
        return m_itemPictures.value(index);
    }
    m_itemPictures.insert(index, {});
    const QUrl url = m_items.at(index).picture;
    fetchPicture(url, [this, index, url](const QByteArray& bytes) {
        const QImage image = QImage::fromData(bytes);
        if (image.isNull() || index >= m_items.size() || m_items.at(index).picture != url) {
            return;
        }
        constexpr QSize kSmall(192, 120);
        m_itemPictures[index] = dataAddress(
            image.scaled(kSmall, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation), "JPEG",
            u"jpeg"_s);
        emit itemPictureReady(index, m_itemPictures.value(index));
    });
    return {};
}

QVariantList Media::browsers() {
    struct Browser {
        QString id;
        QString name;
        QStringList folders;
    };
    static const QList<Browser> known{
        {.id = u"firefox"_s,
         .name = u"Firefox"_s,
         .folders = {u".mozilla/firefox"_s, u".config/mozilla/firefox"_s,
                     u"snap/firefox/common/.mozilla/firefox"_s}},
        {.id = u"chrome"_s, .name = u"Google Chrome"_s, .folders = {u".config/google-chrome"_s}},
        {.id = u"chromium"_s,
         .name = u"Chromium"_s,
         .folders = {u".config/chromium"_s, u"snap/chromium/common/chromium"_s}},
        {.id = u"brave"_s,
         .name = u"Brave"_s,
         .folders = {u".config/BraveSoftware/Brave-Browser"_s}},
        {.id = u"edge"_s, .name = u"Microsoft Edge"_s, .folders = {u".config/microsoft-edge"_s}},
        {.id = u"vivaldi"_s, .name = u"Vivaldi"_s, .folders = {u".config/vivaldi"_s}},
        {.id = u"opera"_s, .name = u"Opera"_s, .folders = {u".config/opera"_s}}};
    QVariantList result;
    const QDir home = QDir::home();
    for (const Browser& browser : known) {
        if (std::ranges::any_of(browser.folders,
                                [&home](const QString& folder) { return home.exists(folder); })) {
            result << QVariantMap{{u"value"_s, browser.id}, {u"label"_s, browser.name}};
        }
    }
    return result;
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
                        {u"runtime"_s, runtime()},
                        {u"browser"_s, preferences::downloadBrowser()}};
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

QString Media::downloadItems(const QList<int>& chosen, const QString& what) {
    if (const QString programs = downloaderMissing(); !programs.isEmpty()) {
        return tr("Install %1 first.").arg(programs);
    }
    // Lists inside the list are asked for by their own address, all others by their place.
    QList<int> places;
    QStringList links;
    int place = 0;
    for (int i = 0; i < m_items.size(); ++i) {
        const QUrl& list = m_items.at(i).list;
        place += list.isEmpty() ? 1 : 0;
        if (chosen.contains(i) && list.isEmpty()) {
            places << place;
        } else if (chosen.contains(i)) {
            links << list.toString(QUrl::FullyEncoded);
        }
    }
    const bool gallery = m_found.value(u"gallery"_s).toBool();
    const QString page = m_found.value(u"link"_s).toString();
    QVariantMap options{{u"link"_s, page},
                        {u"what"_s, what},
                        {u"gallery"_s, gallery},
                        {u"runtime"_s, runtime()},
                        {u"browser"_s, preferences::downloadBrowser()}};
    QList<QVariantMap> parts;
    if (chosen.size() == m_items.size() && m_found.value(u"more"_s).toBool()) {
        options.insert(u"links"_s, QStringList{page}); // Also those that are not listed.
        parts << options;
    } else {
        if (!places.isEmpty()) {
            options.insert(u"items"_s, core::itemRanges(places));
            options.insert(u"count"_s, places.size());
            parts << options;
        }
        if (!links.isEmpty()) {
            options.remove(u"items"_s);
            options.remove(u"count"_s);
            options.insert(u"links"_s, links);
            parts << options;
        }
    }
    const QString title = m_found.value(u"title"_s).toString();
    // The same folder the next time: what is there already is not fetched again.
    const QString name = fileName(title);
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) +
                           u'/' + (name.isEmpty() ? QUrl(page).host() : name);
    for (const QVariantMap& part : std::as_const(parts)) {
        MediaJobs::Job job;
        job.command = core::mediaCommand(u"download"_s, {}, part, folder + u'/');
        if (!job.command.problem.isEmpty()) {
            return problemText(job.command.problem);
        }
        job.title = title;
        job.target = folder;
        addDownload(job, {});
    }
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
        if (file.exists()) {
            QStringList details{map.value(u"name"_s).toString()};
            if (file.isDir()) {
                details << tr("%n file(s)", nullptr,
                              static_cast<int>(filesIn(file.filePath()).size()));
                map.insert(u"folder"_s, true);
            } else {
                details << sizeText(file.size());
            }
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
        const QString name = fileName(m_found.value(u"title"_s).toString());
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

void Media::openProject(const QString& path) {
    m_editor.openPath(path);
    open(u"editor"_s, {}, {}, {});
}

void Media::toDownloader(const QString& link) {
    open(u"download"_s, {}, {}, {});
    if (!link.isEmpty()) {
        lookUp(link);
    }
}

} // namespace daylayer::app
