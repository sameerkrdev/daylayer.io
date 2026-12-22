// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/tools/tool_files.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>
#include <functional>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMostLooked = 200'000; // Names, so that a search ends.

bool isIn(const QString& path, const QString& folder) {
    return path == folder || path.startsWith(folder + u'/');
}

// Whether a part of the path below `folder` is hidden or usually holds keys.
bool isPrivate(const QString& path, const QString& folder) {
    const QStringList parts = path.sliced(folder.size()).split(u'/', Qt::SkipEmptyParts);
    return std::ranges::any_of(
        parts, [](const QString& part) { return part.startsWith(u'.') || isSecretName(part); });
}

// `real` has no links in it.
bool isAllowed(const QString& real, const QStringList& folders) {
    return !real.isEmpty() && std::ranges::any_of(folders, [&real](const QString& folder) {
        const QString root = QFileInfo(folder).canonicalFilePath();
        return !root.isEmpty() && root != u"/" && isIn(real, root) && !isPrivate(real, root);
    });
}

} // namespace

bool canBeToolFolder(const QString& folder, const QString& home) {
    const QString real = QFileInfo(folder).canonicalFilePath();
    const QString realHome = QFileInfo(home).canonicalFilePath();
    if (real.isEmpty() || !QFileInfo(real).isDir()) {
        return false;
    }
    if (!realHome.isEmpty() && realHome != u"/" && isIn(real, realHome)) {
        return !isPrivate(real, realHome);
    }
    // Not the folder with all drives, but one of them or a folder on it.
    const QStringList drives{u"/media/"_s, u"/run/media/"_s, u"/mnt/"_s};
    return std::ranges::any_of(drives, [&real](const QString& place) {
        return real.startsWith(place) && !isPrivate(real, place.chopped(1));
    });
}

bool isSecretName(const QString& name) {
    static const QRegularExpression kSecret(
        uR"(^(id_(rsa|dsa|ecdsa|ed25519)(_sk)?|.*\.(pem|key|p12|pfx|jks|keystore|kdbx?|gpg|pgp|asc|ppk|ovpn|env)|env|credentials(\..*)?|secrets?(\..*)?|passwords?(\..*)?|login data|logins\.json|key[34]\.db|cookies(\.sqlite)?)$)"_s,
        QRegularExpression::CaseInsensitiveOption);
    return kSecret.match(name).hasMatch();
}

QString allowedPath(const QString& path, const QStringList& folders) {
    if (path.isEmpty()) {
        return {};
    }
    QStringList tries{path};
    if (path.startsWith(u"~/")) {
        tries = {QDir::homePath() + path.sliced(1)};
    } else if (!path.startsWith(u'/')) {
        tries.clear();
        for (const QString& folder : folders) {
            tries.append(folder + u'/' + path);
        }
    }
    for (const QString& entry : std::as_const(tries)) {
        const QString real = QFileInfo(entry).canonicalFilePath();
        if (isAllowed(real, folders)) {
            return real;
        }
    }
    return {};
}

std::optional<ToolFile> readAllowed(const QString& path, const QStringList& folders, qint64 most) {
    const QString real = allowedPath(path, folders);
    // Only ordinary files: opening a pipe would wait for ever.
    if (real.isEmpty() || !QFileInfo(real).isFile()) {
        return std::nullopt;
    }
    QFile file(real);
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
#ifdef Q_OS_LINUX
    // Another program may have put a link there meanwhile: look at what was opened.
    if (!isAllowed(QFile::symLinkTarget(u"/proc/self/fd/%1"_s.arg(file.handle())), folders)) {
        return std::nullopt;
    }
#endif
    return ToolFile{.path = real, .data = file.read(most), .size = file.size()};
}

QStringList findAllowed(const QString& words, const QStringList& folders, qsizetype most,
                        const std::atomic<bool>& stop) {
    const QStringList wanted = words.split(u' ', Qt::SkipEmptyParts);
    QList<std::pair<QDateTime, QString>> found;
    QStringList open;
    for (const QString& folder : folders) {
        if (const QString real = QFileInfo(folder).canonicalFilePath(); isAllowed(real, folders)) {
            open.append(real);
        }
    }
    open.removeDuplicates();
    qsizetype looked = 0;
    while (!open.isEmpty() && looked < kMostLooked && !stop) {
        // Hidden ones are not listed, and links are not followed.
        const QFileInfoList entries =
            QDir(open.takeLast())
                .entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
        for (const QFileInfo& entry : entries) {
            ++looked;
            const QString name = entry.fileName();
            if (isSecretName(name)) {
                continue;
            }
            if (entry.isDir() && name != u"node_modules" && name != u"__pycache__") {
                open.append(entry.filePath());
            }
            if (std::ranges::all_of(wanted, [&name](const QString& word) {
                    return name.contains(word, Qt::CaseInsensitive);
                })) {
                found.append({entry.lastModified(), entry.filePath()});
            }
        }
    }
    std::ranges::sort(found, std::greater(), &std::pair<QDateTime, QString>::first);
    QStringList result;
    for (const auto& [changed, path] : std::as_const(found)) {
        if (result.size() >= most) {
            break;
        }
        if (!result.contains(path)) { // One chosen folder may be in another.
            result.append(path);
        }
    }
    return result;
}

} // namespace daylayer::core
