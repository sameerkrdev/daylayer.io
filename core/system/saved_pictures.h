// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>

namespace daylayer::core {

// A screenshot that Daylayer saved, for tidying old ones by itself (CAP-060). Times are
// milliseconds since 1970.
struct SavedPicture {
    QString path;
    qint64 size = 0;
    qint64 modified = 0; // The file's own time, right after it was written.
    bool kept = false;

    bool operator==(const SavedPicture&) const = default;
};

[[nodiscard]] QList<SavedPicture> savedPicturesFromJson(const QByteArray& json);
[[nodiscard]] QByteArray savedPicturesToJson(const QList<SavedPicture>& pictures);

// The file as it is now.
struct PictureNow {
    qint64 size = 0;
    qint64 modified = 0;
    bool plainFile = false; // Not a link or a folder.
};

enum class Tidy : quint8 {
    Leave,
    Trash,
    Forget, // It is not the file that was saved any more, so it is the user's.
};
// What to do with one picture when those older than `days` go. `file` is empty when it is gone.
[[nodiscard]] Tidy tidyPicture(const SavedPicture& picture, const std::optional<PictureNow>& file,
                               qint64 now, int days);

} // namespace daylayer::core
