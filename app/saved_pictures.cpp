// SPDX-License-Identifier: GPL-3.0-or-later
#include "saved_pictures.h"

#include "core/system/saved_pictures.h"
#include "preferences.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <optional>

namespace daylayer::app::saved_pictures {

using namespace Qt::StringLiterals;

namespace {

QString listFile() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
           u"/saved-pictures.json"_s;
}

QList<core::SavedPicture> read() {
    QFile file(listFile());
    return file.open(QIODevice::ReadOnly) ? core::savedPicturesFromJson(file.readAll())
                                          : QList<core::SavedPicture>();
}

bool write(const QList<core::SavedPicture>& pictures) {
    QDir().mkpath(QFileInfo(listFile()).path());
    QSaveFile file(listFile());
    const QByteArray json = core::savedPicturesToJson(pictures);
    return file.open(QIODevice::WriteOnly) &&
           file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) &&
           file.write(json) == json.size() && file.commit();
}

std::optional<core::PictureNow> now(const QString& path) {
    const QFileInfo info(path);
    if (!info.exists()) {
        return {};
    }
    return core::PictureNow{.size = info.size(),
                            .modified = info.lastModified().toMSecsSinceEpoch(),
                            .plainFile = info.isFile() && !info.isSymLink()};
}

} // namespace

void remember(const QString& path) {
    const std::optional<core::PictureNow> file = now(path);
    if (preferences::screenshotTidyDays() <= 0 || !file) {
        return;
    }
    QList<core::SavedPicture> pictures = read();
    pictures.removeIf([&path](const core::SavedPicture& old) { return old.path == path; });
    pictures.append({.path = path, .size = file->size, .modified = file->modified});
    write(pictures);
}

int tidy() {
    const int days = preferences::screenshotTidyDays();
    if (days <= 0) {
        return 0;
    }
    const QList<core::SavedPicture> before = read();
    QList<core::SavedPicture> after;
    int moved = 0;
    for (const core::SavedPicture& picture : before) {
        if (!QFileInfo::exists(QFileInfo(picture.path).path())) {
            after.append(picture); // Its disk is not there now.
            continue;
        }
        const core::Tidy choice = core::tidyPicture(picture, now(picture.path),
                                                    QDateTime::currentMSecsSinceEpoch(), days);
        if (choice == core::Tidy::Trash && QFile::moveToTrash(picture.path)) {
            ++moved;
        } else if (choice != core::Tidy::Forget) {
            after.append(picture);
        }
    }
    if (after != before) {
        write(after);
    }
    return moved;
}

bool isListed(const QString& path, bool& kept) {
    if (preferences::screenshotTidyDays() <= 0) {
        return false;
    }
    const QList<core::SavedPicture> pictures = read();
    const auto found = std::ranges::find(pictures, path, &core::SavedPicture::path);
    kept = found != pictures.end() && found->kept;
    return found != pictures.end();
}

void keep(const QString& path, bool kept) {
    QList<core::SavedPicture> pictures = read();
    const auto found = std::ranges::find(pictures, path, &core::SavedPicture::path);
    if (found != pictures.end()) {
        found->kept = kept;
        write(pictures);
    }
}

} // namespace daylayer::app::saved_pictures
