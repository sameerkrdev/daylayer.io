// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/video_editor.h"

#include "core/ai/private_file.h"
#include "core/dictation/dictation.h"
#include "core/media/media_info.h"
#include "launcher/clipboard_history.h"
#include "output_files.h"
#include "platform/linux/portal.h"
#include "preferences.h"
#include "program_job.h"
#include "speech_models.h"
#include "use_in.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMimeDatabase>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>

#include <algorithm>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr std::chrono::hours kListenTime{2}; // A slow computer takes longer than the video.
constexpr double kPictureLength = 4;         // Of a picture or a text that is new.

QString projectFolder() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/video-projects"_s;
}

QString freeProjectPath(const QString& name) {
    constexpr qsizetype kLongest = 60;
    const QString base = name.left(kLongest).trimmed();
    QString path = u"%1/%2.json"_s.arg(projectFolder(), base);
    for (int number = 2; QFileInfo::exists(path); ++number) {
        path = u"%1/%2 %3.json"_s.arg(projectFolder(), base).arg(number);
    }
    return path;
}

} // namespace

VideoEditor::VideoEditor(MediaJobs& jobs, QObject* parent) : QObject(parent), m_jobs(jobs) {
    connect(&m_player, &VideoPlayer::pictureChanged, this, &VideoEditor::pictureChanged);
    connect(&m_player, &VideoPlayer::moved, this, &VideoEditor::moved);
    connect(&m_player, &VideoPlayer::playingChanged, this, &VideoEditor::playingChanged);
    connect(&m_player, &VideoPlayer::failed, this, &VideoEditor::failed);
    constexpr int kKeepMs = 800;
    m_keep.setSingleShot(true);
    m_keep.setInterval(kKeepMs);
    connect(&m_keep, &QTimer::timeout, this, &VideoEditor::keep);
}

VideoEditor::~VideoEditor() {
    if (m_keep.isActive() && nameIt()) {
        (void)write(m_path);
    }
}

void VideoEditor::setSaved(bool saved) {
    if (std::exchange(m_saved, saved) != saved) {
        emit savedChanged();
    }
}

void VideoEditor::keep() {
    m_keep.stop();
    if (!nameIt()) { // Nothing is in it yet.
        setSaved(true);
    } else if (write(m_path)) {
        m_saved = false; // Its name may be new too.
        setSaved(true);
    } else {
        emit failed(tr("Could not keep the project."));
    }
}

bool VideoEditor::nameIt() {
    if (!m_path.isEmpty()) {
        return true;
    }
    QString first;
    if (!m_project.clips.isEmpty()) {
        first = m_project.clips.constFirst().file;
    } else if (!m_project.pictures.isEmpty()) {
        first = m_project.pictures.constFirst().file;
    } else if (!m_project.music.isEmpty()) {
        first = m_project.music.constFirst().file;
    } else if (m_project.texts.isEmpty()) {
        return false;
    }
    const QString name = QFileInfo(first).completeBaseName();
    m_path = freeProjectPath(name.isEmpty() ? tr("Video") : name);
    return true;
}

QString VideoEditor::name() const {
    return m_path.isEmpty() ? tr("New project") : QFileInfo(m_path).completeBaseName();
}

QVariantList VideoEditor::projects() {
    QVariantList result;
    const QDateTime now = QDateTime::currentDateTime();
    for (const QFileInfo& file :
         QDir(projectFolder()).entryInfoList({u"*.json"_s}, QDir::Files, QDir::Time)) {
        QFile json(file.filePath());
        const QString film =
            json.open(QIODevice::ReadOnly)
                ? QJsonDocument::fromJson(json.readAll())[u"clips"][0][u"file"].toString()
                : QString();
        result << QVariantMap{{u"path"_s, file.filePath()},
                              {u"name"_s, file.completeBaseName()},
                              {u"film"_s, film}, // Its first clip.
                              {u"changed"_s, agoText(file.lastModified(), now)}};
    }
    return result;
}

bool VideoEditor::read(const QString& path, core::VideoProject& project) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject() || !document.object().contains(u"clips")) {
        return false;
    }
    project = core::videoProject(document.object());
    return true;
}

bool VideoEditor::write(const QString& path) const {
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) &&
           file.write(QJsonDocument(core::projectJson(m_project)).toJson()) >= 0 && file.commit();
}

void VideoEditor::open() {
    if (std::exchange(m_opened, true)) {
        return;
    }
    // Until 2027 there was one project, in a file without a name.
    const QString before = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
                           u"/video-project.json"_s;
    if (core::VideoProject project; QFileInfo::exists(before) && read(before, project)) {
        show(project, {});
        if (nameIt()) {
            QDir().mkpath(projectFolder());
            if (!QFile::rename(before, m_path)) {
                m_path = before;
            }
        }
        emit savedChanged();
        return;
    }
    if (const QVariantList all = projects(); !all.isEmpty()) {
        openPath(all.constFirst().toMap().value(u"path"_s).toString());
    }
}

void VideoEditor::show(const core::VideoProject& project, const QString& path) {
    if (m_keep.isActive()) {
        keep();
    }
    stopListening();
    // What can be undone belongs to the other project, as do the files.
    m_undo.clear();
    m_redo.clear();
    m_lastChange.clear();
    for (const QVariant& file : std::exchange(m_files, {})) {
        m_previews.forget(file.toMap().value(u"file"_s).toString());
    }
    m_project = project;
    m_path = path;
    emit filesChanged();
    emit projectChanged();
    emit savedChanged();
    bringProjectFiles();
    m_player.show(m_project, 0);
}

void VideoEditor::openPath(const QString& path) {
    m_opened = true;
    if (!m_path.isEmpty() && path == m_path) {
        return;
    }
    (void)core::readKeptFile(path); // Puts a damaged one aside.
    core::VideoProject project;
    if (!read(path, project)) {
        emit failed(tr("This is not a video project."));
        return;
    }
    const bool own = QFileInfo(path).absolutePath() == projectFolder();
    show(project, own ? path : freeProjectPath(QFileInfo(path).completeBaseName()));
    if (!own) {
        keep();
    }
}

void VideoEditor::pause() {
    m_player.stop();
    if (m_keep.isActive()) {
        keep();
    }
}

void VideoEditor::bringProjectFiles() {
    QStringList paths;
    for (const core::VideoClip& clip : std::as_const(m_project.clips)) {
        paths << clip.file;
    }
    for (const core::VideoPicture& picture : std::as_const(m_project.pictures)) {
        paths << picture.file;
    }
    for (const core::VideoMusic& music : std::as_const(m_project.music)) {
        paths << music.file;
    }
    paths.removeDuplicates();
    for (const QString& path : std::as_const(paths)) {
        if (QFileInfo::exists(path)) {
            add(path, {});
        } else {
            emit failed(tr("%1 is not there any more.").arg(path));
        }
    }
}

QVariantMap VideoEditor::project() const {
    QVariantMap result = core::projectJson(m_project).toVariantMap();
    QVariantList clips = result.value(u"clips"_s).toList();
    for (qsizetype i = 0; i < clips.size(); ++i) {
        QVariantMap clip = clips.at(i).toMap();
        clip.insert(u"start"_s, m_project.start(i));
        clip.insert(u"length"_s, m_project.clips.at(i).length());
        clip.insert(u"over"_s, m_project.transitionAfter(i));
        clips[i] = clip;
    }
    result.insert(u"clips"_s, clips);
    QVariantList pictures = result.value(u"pictures"_s).toList();
    for (qsizetype i = 0; i < pictures.size(); ++i) {
        QVariantMap picture = pictures.at(i).toMap();
        picture.insert(u"length"_s, m_project.pictures.at(i).length());
        pictures[i] = picture;
    }
    result.insert(u"pictures"_s, pictures);
    return result;
}

void VideoEditor::apply(const core::VideoProject& project) {
    m_project = project;
    emit projectChanged();
    setSaved(false);
    m_keep.start();
    m_player.show(m_project, m_player.position());
}

void VideoEditor::set(const core::VideoProject& project, const QString& what) {
    constexpr int kTogetherMs = 900;
    constexpr qsizetype kMost = 200;
    if (core::projectJson(project) == core::projectJson(m_project)) {
        return;
    }
    const bool together = m_held ? std::exchange(m_heldStep, true)
                                 : !what.isEmpty() && what == m_lastChange &&
                                       m_sinceChange.isValid() &&
                                       m_sinceChange.elapsed() <= kTogetherMs;
    if (!together) {
        m_undo << m_project;
        if (m_undo.size() > kMost) {
            m_undo.removeFirst();
        }
    }
    m_lastChange = what;
    m_sinceChange.start();
    m_redo.clear();
    apply(project);
}

void VideoEditor::hold(bool on) {
    m_held = on;
    m_heldStep = false;
    m_lastChange.clear();
}

void VideoEditor::undo() {
    if (!m_undo.isEmpty()) {
        m_redo << m_project;
        m_lastChange.clear();
        apply(m_undo.takeLast());
    }
}

void VideoEditor::redo() {
    if (!m_redo.isEmpty()) {
        m_undo << m_project;
        m_lastChange.clear();
        apply(m_redo.takeLast());
    }
}

QVariantMap VideoEditor::file(const QString& path) const {
    const auto found = std::ranges::find_if(m_files, [&path](const QVariant& entry) {
        return entry.toMap().value(u"file"_s).toString() == path;
    });
    return found == m_files.end() ? QVariantMap() : found->toMap();
}

void VideoEditor::bring(const QList<QUrl>& urls, const QVariantMap& spot) {
    for (const QUrl& url : urls) {
        if (url.isLocalFile()) {
            add(url.toLocalFile(), spot);
        }
    }
}

void VideoEditor::chooseFiles() {
    platform::chooseFiles(this, tr("Videos, pictures and music"),
                          [this](const QList<QUrl>& urls) { bring(urls, {}); });
}

void VideoEditor::add(const QString& path, const QVariantMap& spot) {
    if (!file(path).isEmpty()) {
        placeAt(path, spot);
        return;
    }
    const QString name = QFileInfo(path).fileName();
    if (QMimeDatabase().mimeTypeForFile(path).name().startsWith(u"image/")) {
        m_files << QVariantMap{{u"file"_s, path},
                               {u"name"_s, name},
                               {u"kind"_s, u"image"_s},
                               {u"seconds"_s, 0},
                               {u"picture"_s, QUrl::fromLocalFile(path)}};
        emit filesChanged();
        m_previews.add(path, u"image"_s, 0, false);
        placeAt(path, spot);
        return;
    }
    runProgram({.command = QStringList{u"ffprobe"_s} + core::probeArguments(path), .input = {}},
               this, [this, path, name, spot](const ProgramResult& result) {
                   const core::MediaInfo info = core::mediaInfo(result.output);
                   if (!info.video && !info.audio) {
                       emit failed(result.output.isEmpty() && result.error.isEmpty()
                                       ? tr("FFmpeg is not installed.")
                                       : tr("%1 is not a video, a picture or a sound.").arg(name));
                       return;
                   }
                   if (file(path).isEmpty()) {
                       m_files << QVariantMap{{u"file"_s, path},
                                              {u"name"_s, name},
                                              {u"kind"_s, info.video ? u"video"_s : u"sound"_s},
                                              {u"seconds"_s, info.seconds},
                                              {u"sound"_s, info.audio},
                                              {u"width"_s, info.size.width()},
                                              {u"height"_s, info.size.height()},
                                              {u"picture"_s, QUrl()}};
                       emit filesChanged();
                       m_previews.add(path, info.video ? u"video"_s : u"sound"_s, info.seconds,
                                      info.audio);
                       if (info.video) {
                           makeThumbnail(path, info.seconds / 4);
                       }
                   }
                   placeAt(path, spot);
               });
}

void VideoEditor::makeThumbnail(const QString& path, double at) {
    const QString target = m_thumbnails.filePath(u"%1.jpg"_s.arg(++m_thumbnail));
    runProgram({.command = {u"ffmpeg"_s, u"-nostdin"_s, u"-loglevel"_s, u"error"_s, u"-ss"_s,
                            QString::number(at), u"-i"_s, u"file:"_s + path, u"-frames:v"_s, u"1"_s,
                            u"-vf"_s, u"scale=240:-2"_s, target},
                .input = {}},
               this, [this, path, target](const ProgramResult& result) {
                   for (QVariant& entry : m_files) {
                       QVariantMap map = entry.toMap();
                       if (result.ok && map.value(u"file"_s) == path) {
                           map.insert(u"picture"_s, QUrl::fromLocalFile(target));
                           entry = map;
                           emit filesChanged();
                       }
                   }
               });
}

void VideoEditor::forget(const QString& file) {
    m_files.removeIf(
        [&file](const QVariant& entry) { return entry.toMap().value(u"file"_s) == file; });
    emit filesChanged();
    m_previews.forget(file);
}

void VideoEditor::place(const QString& path, bool over) {
    const bool sound = file(path).value(u"kind"_s) == u"sound"_s;
    placeAt(path, {{u"kind"_s, over ? u"pictures"_s : u"clips"_s},
                   {u"track"_s, 0},
                   {u"at"_s, over || sound ? position() : length()}});
}

void VideoEditor::placeAt(const QString& path, const QVariantMap& wanted) {
    const QVariantMap found = file(path);
    if (found.isEmpty() || wanted.isEmpty()) {
        return;
    }
    QVariantMap spot = wanted;
    if (spot.value(u"kind"_s) == u"end"_s) {
        spot = {{u"kind"_s, u"clips"_s},
                {u"at"_s, found.value(u"kind"_s) == u"sound"_s ? position() : length()}};
    }
    core::VideoProject project = m_project;
    const QString kind = found.value(u"kind"_s).toString();
    const QString row = spot.value(u"kind"_s).toString();
    const double seconds = found.value(u"seconds"_s).toDouble();
    const double at = std::max(0.0, spot.value(u"at"_s).toDouble());
    const int track = std::max(0, spot.value(u"track"_s).toInt());
    if (kind == u"sound") {
        project.music << core::VideoMusic{.file = path,
                                          .at = at,
                                          .from = 0,
                                          .to = seconds,
                                          .whole = seconds,
                                          .track = row == u"music" ? track : 0};
        core::settle(project, u"music"_s, project.music.size() - 1);
        set(project);
        return;
    }
    const bool image = kind == u"image";
    const core::VideoClip clip{.file = path,
                               .image = image,
                               .sound = found.value(u"sound"_s).toBool(),
                               .from = 0,
                               .to = image ? kPictureLength : seconds,
                               .whole = seconds,
                               .transition = {}};
    if (row == u"pictures") {
        core::VideoPicture picture{clip};
        picture.at = at;
        picture.track = track;
        project.pictures << picture;
        core::settle(project, row, project.pictures.size() - 1);
    } else {
        // The first video gives the project its shape, as most people want.
        if (project.clips.isEmpty() && !image) {
            const QJsonObject shaped{{u"width"_s, found.value(u"width"_s).toInt()},
                                     {u"height"_s, found.value(u"height"_s).toInt()}};
            project.size = core::videoProject(shaped).size;
        }
        project.clips.insert(project.clipPlace(at), clip);
    }
    set(project);
}

void VideoEditor::addText(const QString& words) {
    constexpr qsizetype kMost = 300;
    core::VideoProject project = m_project;
    project.texts << core::VideoText{
        .text = words.trimmed().isEmpty() ? tr("Your text") : words.trimmed().left(kMost),
        .from = position(),
        .to = position() + kPictureLength};
    core::settle(project, u"texts"_s, project.texts.size() - 1);
    set(project);
}

void VideoEditor::chooseSubtitles() {
    platform::chooseFile(this, tr("Subtitles (SRT or VTT)"), false, [this](const QUrl& url) {
        QFile file(url.toLocalFile());
        constexpr qint64 kMost = 4LL * 1024 * 1024;
        const QList<core::VideoText> texts =
            file.open(QIODevice::ReadOnly)
                ? core::subtitleTexts(QString::fromUtf8(file.read(kMost)))
                : QList<core::VideoText>();
        if (texts.isEmpty()) {
            emit failed(tr("There are no subtitles in it."));
            return;
        }
        addTexts(texts);
    });
}

void VideoEditor::addTexts(const QList<core::VideoText>& texts) {
    core::VideoProject project = m_project;
    for (const core::VideoText& text : texts) {
        project.texts << text;
        core::settle(project, u"texts"_s, project.texts.size() - 1);
    }
    set(project);
}

void VideoEditor::listenForSubtitles() {
    if (m_listening != nullptr) {
        return;
    }
    if (m_project.clips.isEmpty()) {
        emit failed(tr("Add a video first."));
        return;
    }
    const SpeechModels::Choice choice = SpeechModels::chosen();
    if (choice.model.program == core::SpeechProgram::TinyAsr) {
        emit failed(tr("TinyASR does not say when a word was spoken. Choose a Whisper model in "
                       "the settings of Dictation for this."));
        return;
    }
    if (!choice.ready()) {
        emit failed(tr("This needs a speech model. Get one in the settings of Dictation."));
        return;
    }
    const auto folder = std::make_shared<QTemporaryDir>();
    const TextFiles texts = writeTexts(m_project);
    QStringList graph = core::videoGraph(m_project, texts.files);
    graph.last() += u";[v]nullsink"_s;
    setListening(runProgram(
        {.command = QStringList{u"ffmpeg"_s, u"-nostdin"_s, u"-loglevel"_s, u"error"_s} + graph +
                    QStringList{u"-map"_s, u"[a]"_s, u"-ac"_s, u"1"_s, u"-ar"_s, u"16000"_s,
                                folder->filePath(u"subtitles.wav"_s)},
         .input = {},
         .limit = kListenTime},
        this, [this, folder, texts](const ProgramResult& result) {
            if (result.ok) {
                writeDown(folder);
            } else {
                setListening(nullptr);
                emit failed(tr("Could not read the sound of the video."));
            }
        }));
}

void VideoEditor::writeDown(const std::shared_ptr<QTemporaryDir>& folder) {
    const SpeechModels::Choice choice = SpeechModels::chosen();
    const QStringList arguments = core::speechArguments(
        choice.model.program,
        {.model = choice.path,
         .sound = folder->filePath(u"subtitles.wav"_s),
         .folder = folder->path(),
         .language = core::speechLanguage(choice.model, preferences::dictationLanguage()),
         .words = preferences::dictationVocabulary(),
         .subtitles = true});
    setListening(runProgram(
        {.command = QStringList{core::speechProgramName(choice.model.program)} + arguments,
         .input = {},
         .limit = kListenTime},
        this, [this, folder](const ProgramResult& result) {
            setListening(nullptr);
            QFile file(folder->filePath(u"subtitles.srt"_s));
            const QList<core::VideoText> texts =
                result.ok && file.open(QIODevice::ReadOnly)
                    ? core::subtitleTexts(QString::fromUtf8(file.readAll()))
                    : QList<core::VideoText>();
            if (texts.isEmpty()) {
                emit failed(result.ok ? tr("No speech was found in it.")
                                      : tr("Could not write down what is said."));
                return;
            }
            addTexts(texts);
        }));
}

void VideoEditor::setListening(QProcess* process) {
    m_listening = process;
    emit listeningChanged();
}

void VideoEditor::stopListening() {
    if (m_listening != nullptr) {
        delete m_listening; // Which stops it.
        setListening(nullptr);
    }
}

void VideoEditor::change(const QString& kind, int index, const QVariantMap& values) {
    QJsonObject json = core::projectJson(m_project);
    QJsonArray list = json.value(kind).toArray();
    if (index < 0 || index >= list.size()) {
        return;
    }
    QJsonObject item = list.at(index).toObject();
    for (const auto& [key, value] : values.asKeyValueRange()) {
        item.insert(key, QJsonValue::fromVariant(value));
    }
    list[index] = item;
    json.insert(kind, list);
    const core::VideoProject project = core::videoProject(json);
    // What would make it vanish, such as an end before its start, is not a change.
    if (core::projectJson(project).value(kind).toArray().size() == list.size()) {
        set(project, kind + QString::number(index) + values.keys().join(u','));
    }
}

void VideoEditor::changeProject(const QVariantMap& values) {
    QJsonObject json = core::projectJson(m_project);
    for (const auto& [key, value] : values.asKeyValueRange()) {
        json.insert(key, QJsonValue::fromVariant(value));
    }
    set(core::videoProject(json), values.keys().join(u','));
}

void VideoEditor::move(int from, int to) {
    core::VideoProject project = m_project;
    if (from >= 0 && from < project.clips.size() && to >= 0 && to < project.clips.size() &&
        from != to) {
        project.clips.move(from, to);
        set(project);
    }
}

int VideoEditor::moveTo(const QString& kind, int index, const QVariantMap& spot) {
    core::VideoProject project = m_project;
    const QString row = spot.value(u"kind"_s).toString();
    const double at = std::max(0.0, spot.value(u"at"_s).toDouble());
    const int track = std::max(0, spot.value(u"track"_s).toInt());
    const auto within = [index](const auto& list) { return index >= 0 && index < list.size(); };
    qsizetype now = index;
    if (kind == u"clips" && row == u"pictures" && within(project.clips)) {
        core::liftClip(project, index, at, track);
        now = project.pictures.size() - 1;
    } else if (kind == u"pictures" && row == u"clips" && within(project.pictures)) {
        now = project.clipPlace(at);
        core::lowerPicture(project, index, now);
    } else if (kind == u"pictures" && within(project.pictures)) {
        project.pictures[index].at = at;
        project.pictures[index].track = track;
    } else if (kind == u"music" && within(project.music)) {
        project.music[index].at = at;
        project.music[index].track = track;
    } else if (kind == u"texts" && within(project.texts)) {
        core::VideoText& text = project.texts[index];
        text.to += at - text.from;
        text.from = at;
        text.track = track;
    } else {
        return index;
    }
    core::settle(project, row, now);
    set(project);
    return static_cast<int>(now);
}

void VideoEditor::addTrack(const QString& kind) {
    static const QHash<QString, QString> names{{u"texts"_s, u"textTracks"_s},
                                               {u"pictures"_s, u"pictureTracks"_s},
                                               {u"music"_s, u"musicTracks"_s}};
    if (const QString name = names.value(kind); !name.isEmpty()) {
        changeProject({{name, core::projectJson(m_project).value(name).toInt() + 1}});
    }
}

void VideoEditor::removeTrack(const QString& kind, int track) {
    core::VideoProject project = m_project;
    core::removeTrack(project, kind, track);
    set(project);
}

void VideoEditor::duplicate(const QString& kind, int index) {
    QJsonObject json = core::projectJson(m_project);
    QJsonArray list = json.value(kind).toArray();
    if (index >= 0 && index < list.size()) {
        list.insert(index + 1, QJsonValue(list.at(index)));
        json.insert(kind, list);
        core::VideoProject project = core::videoProject(json);
        core::settle(project, kind, index + 1);
        set(project);
    }
}

void VideoEditor::remove(const QString& kind, int index) {
    QJsonObject json = core::projectJson(m_project);
    QJsonArray list = json.value(kind).toArray();
    if (index >= 0 && index < list.size()) {
        list.removeAt(index);
        json.insert(kind, list);
        set(core::videoProject(json));
    }
}

void VideoEditor::split(const QString& kind, int index) {
    core::VideoProject project = m_project;
    const bool one = kind == u"texts" || kind == u"pictures" || kind == u"music";
    if (one ? core::splitItem(project, kind, index, position())
            : core::splitClip(project, position())) {
        set(project);
    } else {
        emit failed(one ? tr("Move the playhead onto what is chosen first.")
                        : tr("Move the playhead into a clip first."));
    }
}

void VideoEditor::startNew() {
    show({}, {});
}

void VideoEditor::removeProject() {
    m_keep.stop();
    if (!m_path.isEmpty() && QFileInfo::exists(m_path) && !QFile::moveToTrash(m_path)) {
        emit failed(tr("Could not move it to the trash."));
        return;
    }
    show({}, {});
}

void VideoEditor::openProject() {
    platform::chooseFile(this, tr("Open a video project"), false,
                         [this](const QUrl& url) { openPath(url.toLocalFile()); });
}

void VideoEditor::saveProject() {
    platform::chooseSaveFile(this, tr("Save the video project"), tr("Video project") + u".json"_s,
                             {}, [this](const QUrl& url) {
                                 if (!write(url.toLocalFile())) {
                                     emit failed(tr("Could not write %1.").arg(url.toLocalFile()));
                                 }
                             });
}

void VideoEditor::seek(double at) {
    m_player.show(m_project, at);
}

void VideoEditor::playOrPause() {
    if (m_player.isPlaying()) {
        m_player.show(m_project, m_player.position());
    } else {
        m_player.play(m_project, m_player.position());
    }
}

void VideoEditor::exportVideo(const QString& format, const QString& quality, int height,
                              const QString& next) {
    if (m_project.clips.isEmpty()) {
        emit failed(tr("Add a video or a picture first."));
        return;
    }
    m_player.show(m_project, m_player.position()); // Not both at once.
    const core::VideoProject project = core::resized(m_project, height);
    const core::VideoExport as = core::videoExport(format, quality);
    const QString first = outputPath({}, QStandardPaths::MoviesLocation, u"Daylayer"_s, as.ending);
    const QFileInfo info(first);
    QString target = first;
    for (int number = 2; QFileInfo::exists(target) || m_jobs.takes(target); ++number) {
        target =
            u"%1/%2 %3%4"_s.arg(info.path(), info.completeBaseName()).arg(number).arg(as.ending);
    }
    const TextFiles texts = writeTexts(project);
    QStringList graph = core::videoGraph(project, texts.files);
    graph.last() += as.graph;
    m_jobs.add({.title = as.ending == u".mp3" ? tr("Sound") : tr("Video"),
                .command = {.program = u"ffmpeg"_s,
                            .arguments = QStringList{u"-nostdin"_s, u"-hide_banner"_s, u"-n"_s,
                                                     u"-loglevel"_s, u"error"_s, u"-progress"_s,
                                                     u"pipe:1"_s} +
                                         graph + as.arguments + QStringList{u"file:"_s + target},
                            .seconds = project.length(),
                            .problem = {}},
                .work = {},
                .target = target,
                .picture = {},
                .keeps = texts.folder,
                .done = [next](const QString& path) {
                    if (!next.isEmpty()) {
                        UseIn::instance().send(next, path);
                    }
                }});
}

QStringList VideoEditor::fonts() {
    QStringList families = QFontDatabase::families();
    // Those that videoProject() takes.
    static const QRegularExpression plain(uR"(^[\p{L}\p{N} ._]{1,80}$)"_s);
    families.removeIf([](const QString& family) { return !plain.match(family).hasMatch(); });
    return families;
}

void VideoEditor::freeze() {
    const double at = position();
    const qsizetype index = core::clipAt(m_project, at);
    if (index < 0 || m_project.clips.at(index).image) {
        emit failed(index < 0 ? tr("Add a video or a picture first.")
                              : tr("This is a picture already."));
        return;
    }
    const core::VideoClip clip = m_project.clips.at(index);
    constexpr double kFrame = 0.05;
    const double in = std::clamp(clip.from + ((at - m_project.start(index)) * clip.speed),
                                 clip.from, std::max(clip.from, clip.to - kFrame));
    // shortcut: these pictures stay when no project has them any more, until there are many.
    const QString folder =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/video-pictures"_s;
    QDir().mkpath(folder);
    const QString still =
        u"%1/%2.png"_s.arg(folder, QUuid::createUuid().toString(QUuid::WithoutBraces));
    runProgram({.command = {u"ffmpeg"_s, u"-nostdin"_s, u"-loglevel"_s, u"error"_s, u"-ss"_s,
                            QString::number(in, 'f', 3), u"-i"_s, u"file:"_s + clip.file,
                            u"-frames:v"_s, u"1"_s, still},
                .input = {}},
               this, [this, at, still, file = clip.file](const ProgramResult& result) {
                   constexpr double kSeconds = 2;
                   core::VideoProject project = m_project;
                   const qsizetype now = core::clipAt(project, at);
                   if (!result.ok || !QFileInfo::exists(still) || now < 0 ||
                       project.clips.at(now).file != file) { // Or it was changed meanwhile.
                       emit failed(tr("Could not take the picture."));
                       return;
                   }
                   core::freezeClip(project, at, still, kSeconds);
                   set(project);
                   add(still, {});
               });
}

void VideoEditor::chooseLut(const QString& kind, int index) {
    platform::chooseFile(this, tr("A colour table (.cube)"), false,
                         [this, kind, index](const QUrl& url) {
                             const QString path = url.toLocalFile();
                             if (path.endsWith(u".cube", Qt::CaseInsensitive)) {
                                 change(kind, index, {{u"lut"_s, path}});
                             } else {
                                 emit failed(tr("This is not a .cube file."));
                             }
                         });
}

void VideoEditor::takePicture() {
    if (m_player.picture().isNull()) {
        return;
    }
    // The preview is small; this one is as large as the video.
    const core::VideoProject rest =
        core::startingAt(m_project, std::min(position(), std::max(0.0, length() - 0.1)));
    const TextFiles texts = writeTexts(rest);
    runProgram({.command = QStringList{u"ffmpeg"_s, u"-nostdin"_s, u"-loglevel"_s, u"error"_s} +
                           core::videoGraph(rest, texts.files) +
                           QStringList{u"-map"_s, u"[v]"_s, u"-frames:v"_s, u"1"_s, u"-f"_s,
                                       u"image2pipe"_s, u"-c:v"_s, u"png"_s, u"pipe:1"_s, u"-map"_s,
                                       u"[a]"_s, u"-t"_s, u"0.04"_s, u"-f"_s, u"null"_s, u"-"_s},
                .input = {}},
               this, [this, texts](const ProgramResult& result) {
                   if (const QImage image = QImage::fromData(result.output); !image.isNull()) {
                       emit pictureTaken(image);
                   } else {
                       emit failed(tr("Could not take the picture."));
                   }
               });
}

} // namespace daylayer::app
