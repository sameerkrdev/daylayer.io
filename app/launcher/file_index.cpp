// SPDX-License-Identifier: GPL-3.0-or-later
#include "file_index.h"

#include "core/files/file_search.h"
#include "core/palette/fuzzy.h"
#include "preferences.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QMetaObject>
#include <QSet>
#include <QStandardPaths>
#include <QStorageInfo>

#include <algorithm>
#include <chrono>
#include <utility>
#include <vector>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

// The names, in one block of memory: hundreds of thousands of separate strings would be large.
struct FileNames {
    struct Entry {
        quint32 folder = 0; // Index into `folders`.
        quint32 start = 0;  // Into `text`.
        quint16 size = 0;
        bool isFolder = false;
    };
    std::vector<QString> folders;
    std::vector<Entry> entries;
    QByteArray text;
};

namespace {

constexpr auto kMaxAge = 60s; // Read the names again after this.
constexpr auto kForgetAfter = 5min;
constexpr std::size_t kMaxEntries = 1'000'000;
constexpr std::size_t kMaxHits = 30;
constexpr qsizetype kMinQuery = 2;
constexpr int kFolderTermScore = 20;
constexpr qsizetype kDepthPenalty = 400;

constexpr qsizetype kHiddenPenalty = 2000;

// What people rarely look for by name: build output and caches of programming tools, programs'
// own data, system folders of Windows and macOS drives, and files no one opens by hand. One per
// line, as in the setting: a name, a path, or a name ending after "*".
const QStringList& usuallyLeftOut() {
    static const QStringList list{
        // Programming: packages, build output, caches, version control.
        u"node_modules"_s, u"bower_components"_s, u"jspm_packages"_s, u"__pycache__"_s,
        u".pytest_cache"_s, u".mypy_cache"_s, u".ruff_cache"_s, u".tox"_s, u".nox"_s, u"venv"_s,
        u".venv"_s, u"site-packages"_s, u".eggs"_s, u"target"_s, u"build"_s, u"dist"_s, u"obj"_s,
        u"CMakeFiles"_s, u".next"_s, u".nuxt"_s, u".svelte-kit"_s, u".turbo"_s, u".parcel-cache"_s,
        u".angular"_s, u".expo"_s, u".dart_tool"_s, u".gradle"_s, u".m2"_s, u".cargo"_s,
        u".rustup"_s, u".npm"_s, u".pnpm-store"_s, u".yarn"_s, u".nvm"_s, u".pyenv"_s, u".conda"_s,
        u".pub-cache"_s, u".ccache"_s, u"Pods"_s, u"DerivedData"_s, u".terraform"_s, u".git"_s,
        u".svn"_s, u".hg"_s, u".idea"_s, u".vscode-server"_s, u"~/go/pkg"_s, u"~/Android/Sdk"_s,
        u"~/.android"_s,
        // Programs' own data: caches, sandboxes, games, the trash.
        u".cache"_s, u"Cache"_s, u"Code Cache"_s, u"GPUCache"_s, u"CachedData"_s, u"DawnCache"_s,
        u"GrShaderCache"_s, u"ShaderCache"_s, u"Service Worker"_s, u"IndexedDB"_s,
        u"blob_storage"_s, u"Crashpad"_s, u"~/.local/share/Trash"_s, u"~/.local/share/flatpak"_s,
        u"~/.local/share/containers"_s, u"~/.local/share/Steam"_s, u"~/.local/lib"_s, u"~/.var"_s,
        u"~/snap"_s, u"~/.wine"_s, u"~/.mozilla"_s, u"~/.steam"_s, u"~/.docker"_s, u"~/.vscode"_s,
        // Drives of other systems.
        u"$Recycle.Bin"_s, u"System Volume Information"_s, u"Windows"_s, u"Program Files"_s,
        u"Program Files (x86)"_s, u"ProgramData"_s, u"AppData"_s, u"Recovery"_s, u"PerfLogs"_s,
        u"$WinREAgent"_s, u".Trashes"_s, u".Spotlight-V100"_s, u".fseventsd"_s, u"lost+found"_s,
        // Files.
        u"*.pyc"_s, u"*.o"_s, u"*.class"_s, u"*.swp"_s, u"*~"_s, u".DS_Store"_s, u"Thumbs.db"_s,
        u"desktop.ini"_s, u"pagefile.sys"_s, u"hiberfil.sys"_s, u"swapfile.sys"_s};
    return list;
}

// What the search leaves out, files and folders: names anywhere ("node_modules"), whole paths
// ("~/Videos") and name endings ("*.pyc"). Under /, the kernel's own folders always are; /run
// only holds the drives, which are places of their own.
struct LeftOut {
    QSet<QString> names;
    QSet<QString> paths{u"/proc"_s, u"/sys"_s, u"/dev"_s, u"/run"_s};
    QStringList endings;
    bool hidden = true;       // Whether hidden files and folders are found.
    core::IgnoreRules global; // ~/.config/daylayer/ignore.

    void add(const QString& line) {
        const QString entry = line.trimmed();
        if (entry.startsWith(u'*')) {
            endings.append(entry.sliced(1));
        } else if (entry.startsWith(u"~/"_s)) {
            paths.insert(QDir::homePath() + entry.sliced(1));
        } else if (entry.startsWith(u'/')) {
            paths.insert(entry);
        } else if (!entry.isEmpty()) {
            names.insert(entry);
        }
    }
    [[nodiscard]] bool has(const QFileInfo& file) const {
        const QString name = file.fileName();
        return (!hidden && name.startsWith(u'.')) || names.contains(name) ||
               paths.contains(file.filePath()) ||
               std::ranges::any_of(endings,
                                   [&name](const QString& end) { return name.endsWith(end); });
    }
};

// Where to look: the home folder, mounted drives and the folders the user added, or the whole
// computer.
QStringList roots(bool wholeComputer, const LeftOut& leftOut) {
    QStringList result{wholeComputer ? u"/"_s : QDir::homePath()};
    for (const QString& line : preferences::filesAlsoSearch().split(u'\n')) {
        const QString folder = QDir::cleanPath(line.trimmed().startsWith(u'~')
                                                   ? QDir::homePath() + line.trimmed().sliced(1)
                                                   : line.trimmed());
        if (folder.startsWith(u'/') && QFileInfo(folder).isDir()) {
            result.append(folder);
        }
    }
    for (const QStorageInfo& volume : QStorageInfo::mountedVolumes()) {
        const QString path = volume.rootPath();
        const bool drive =
            path.startsWith(u"/run/media/"_s) ||
            (!wholeComputer && (path.startsWith(u"/media/"_s) || path.startsWith(u"/mnt/"_s)));
        if (volume.isValid() && volume.isReady() && drive && !leftOut.paths.contains(path)) {
            result.append(path);
        }
    }
    // A folder inside another is read with it.
    result.removeDuplicates();
    result.removeIf([&result](const QString& folder) {
        return std::ranges::any_of(result, [&folder](const QString& other) {
            return other != folder && folder.startsWith(other == u"/" ? other : other + u'/');
        });
    });
    return result;
}

// The ignore files that a folder may hold, as in .gitignore; .ignore is also read by ripgrep and
// fd.
bool isIgnoreFile(const QString& name) {
    return name == u".daylayerignore" || name == u".ignore";
}

// What is in `folder`; `rules` gains the lines of the ignore files among them.
QFileInfoList entriesOf(const QString& folder, std::shared_ptr<const core::IgnoreRules>& rules) {
    QDirIterator files(folder.isEmpty() ? u"/"_s : folder,
                       QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
    QFileInfoList entries;
    while (files.hasNext()) {
        const QFileInfo file = files.nextFileInfo();
        if (QFile text(file.filePath());
            isIgnoreFile(file.fileName()) && text.open(QIODevice::ReadOnly)) {
            auto more = std::make_shared<core::IgnoreRules>(*rules);
            more->add(QString::fromUtf8(text.readAll()), folder);
            rules = std::move(more);
        }
        entries.append(file);
    }
    return entries;
}

std::shared_ptr<const FileNames> namesUnder(const QStringList& roots, const LeftOut& leftOut,
                                            const std::atomic<bool>& stop) {
    auto names = std::make_shared<FileNames>();
    // The ignore rules of each folder: the global ones and those of the folders above.
    auto global = std::make_shared<const core::IgnoreRules>(leftOut.global);
    std::vector<std::shared_ptr<const core::IgnoreRules>> rules;
    for (const QString& root : roots) {
        names->folders.push_back(root == u"/" ? QString() : root); // No "//" in paths below.
        rules.push_back(global);
    }
    // `folders` grows while this goes through it.
    for (std::size_t at = 0; at < names->folders.size() && !stop; ++at) {
        const QString folder = names->folders.at(at);
        std::shared_ptr<const core::IgnoreRules> here = rules.at(at);
        const QFileInfoList entries = entriesOf(folder, here);
        for (const QFileInfo& file : std::as_const(entries)) {
            if (names->entries.size() >= kMaxEntries) {
                break;
            }
            const bool isFolder = file.isDir() && !file.isSymLink();
            if (leftOut.has(file) ||
                (!here->isEmpty() && here->leavesOut(file.filePath(), isFolder))) {
                continue;
            }
            const QByteArray name = file.fileName().toUtf8();
            names->entries.push_back({.folder = static_cast<quint32>(at),
                                      .start = static_cast<quint32>(names->text.size()),
                                      .size = static_cast<quint16>(name.size()),
                                      .isFolder = isFolder});
            names->text += name;
            if (isFolder) {
                names->folders.push_back(file.filePath());
                rules.push_back(here);
            }
        }
    }
    return names;
}

// Every term must be in the name, or, for some of them, in the folder's path.
int fileScore(const QStringList& terms, const QString& name, const QString& folder) {
    if (terms.isEmpty()) {
        return 1; // Only a type or an ending was asked for.
    }
    int total = 0;
    bool inName = false;
    for (const QString& term : terms) {
        // "readme" fits README.md as well as README.
        const int score =
            std::max(core::matchScore(term, name, core::Match::Strict),
                     core::matchScore(term, name.section(u'.', 0, 0), core::Match::Strict));
        if (score > 0) {
            total += score;
            inName = true;
        } else if (folder.contains(term, Qt::CaseInsensitive)) {
            total += kFolderTermScore;
        } else {
            return 0;
        }
    }
    return inName ? total : 0;
}

// `wanted` is the query and the type, as FileIndex::search() keeps them.
QList<FileHit> hitsIn(const FileNames& names, const QString& wanted) {
    struct Scored {
        qsizetype score;
        const FileNames::Entry* entry;
    };
    const core::FileQuery query = core::parseFileQuery(wanted.section(u'\n', 0, 0));
    const auto type = static_cast<core::FileType>(wanted.section(u'\n', 1).toInt());
    const QString ending = u'.' + query.ending;
    const QStringList terms = query.words.split(u' ', Qt::SkipEmptyParts);
    std::vector<Scored> scored;
    for (const FileNames::Entry& entry : names.entries) {
        const QString name =
            QString::fromUtf8(QByteArrayView(names.text).sliced(entry.start, entry.size));
        if (!core::hasType(type, name, entry.isFolder) ||
            (!query.ending.isEmpty() &&
             (entry.isFolder || !name.endsWith(ending, Qt::CaseInsensitive)))) {
            continue;
        }
        const QString& folder = names.folders.at(entry.folder);
        if (const int score = fileScore(terms, name, folder); score > 0) {
            // Among equals: near the top first, and hidden ones last.
            const bool hidden = name.startsWith(u'.') || folder.contains(u"/."_s);
            scored.push_back({.score = (qsizetype{score} * 100) -
                                       (folder.count(u'/') * kDepthPenalty) - name.size() -
                                       (hidden ? kHiddenPenalty : 0),
                              .entry = &entry});
        }
    }
    const std::size_t count = std::min(scored.size(), kMaxHits);
    std::ranges::partial_sort(scored, scored.begin() + static_cast<std::ptrdiff_t>(count),
                              std::ranges::greater(), &Scored::score);
    QList<FileHit> hits;
    for (std::size_t i = 0; i < count; ++i) {
        const FileNames::Entry& entry = *scored.at(i).entry;
        hits.append(
            {.path = names.folders.at(entry.folder) + u'/' +
                     QString::fromUtf8(QByteArrayView(names.text).sliced(entry.start, entry.size)),
             .folder = entry.isFolder});
    }
    return hits;
}

} // namespace

FileIndex::FileIndex(QObject* parent) : QObject(parent) {
    m_threads.setMaxThreadCount(2);
    m_forget.setSingleShot(true);
    m_forget.setInterval(kForgetAfter);
    connect(&m_forget, &QTimer::timeout, this, [this] {
        m_names.reset();
        m_hits.clear();
        m_hitsFor.clear();
        m_wanted.clear();
    });
}

FileIndex::~FileIndex() {
    m_stop = true;
    m_threads.waitForDone();
}

QList<FileHit> FileIndex::search(const QString& query, core::FileType type) {
    const QString typed = query.simplified();
    const core::FileQuery parsed = core::parseFileQuery(typed);
    if (parsed.words.size() < kMinQuery && parsed.ending.isEmpty() && type == core::FileType::All) {
        return {};
    }
    const QString wanted = typed + u'\n' + QString::number(static_cast<int>(type));
    if (wanted == m_hitsFor) {
        return m_hits;
    }
    m_forget.start();
    const bool searching = wanted == m_wanted;
    m_wanted = wanted;
    if (m_names == nullptr || m_age.durationElapsed() > kMaxAge) {
        readNames();
    }
    if (m_names != nullptr && !searching) {
        startSearch();
    }
    return {};
}

void FileIndex::readAgain() {
    m_names.reset();
    m_hits.clear();
    m_hitsFor.clear();
    readNames();
}

QString FileIndex::ignoreFile() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
           u"/daylayer/ignore"_s;
}

void FileIndex::readNames() {
    if (std::exchange(m_reading, true)) {
        return;
    }
    // Settings are read here, on this thread.
    LeftOut leftOut;
    leftOut.hidden = preferences::filesHidden();
    if (QFile file(ignoreFile()); file.open(QIODevice::ReadOnly)) {
        leftOut.global.add(core::expandHome(QString::fromUtf8(file.readAll()), QDir::homePath()),
                           {});
    }
    if (preferences::filesLeaveOutUsual()) {
        for (const QString& line : usuallyLeftOut()) {
            leftOut.add(line);
        }
    }
    for (const QString& line : preferences::filesLeftOut().split(u'\n')) {
        leftOut.add(line);
    }
    m_threads.start([this, places = roots(preferences::filesWholeComputer(), leftOut), leftOut] {
        auto names = namesUnder(places, leftOut, m_stop);
        QMetaObject::invokeMethod(this, [this, names = std::move(names)] {
            m_names = names;
            m_age.start();
            m_reading = false;
            if (!m_wanted.isEmpty()) {
                startSearch();
            }
        });
    });
}

void FileIndex::startSearch() {
    m_threads.start([this, names = m_names, query = m_wanted] {
        QList<FileHit> hits = hitsIn(*names, query);
        QMetaObject::invokeMethod(this, [this, query, hits = std::move(hits)] {
            if (query != m_wanted) {
                return; // Something else has been typed since.
            }
            const bool changed = !hits.isEmpty() || !m_hits.isEmpty();
            m_hitsFor = query;
            m_hits = hits;
            if (changed) {
                emit found();
            }
        });
    });
}

} // namespace daylayer::app
