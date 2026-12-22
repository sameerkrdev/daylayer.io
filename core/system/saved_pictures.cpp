// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/system/saved_pictures.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace daylayer::core {

using namespace Qt::StringLiterals;

QList<SavedPicture> savedPicturesFromJson(const QByteArray& json) {
    QList<SavedPicture> result;
    const QJsonArray saved = QJsonDocument::fromJson(json).array();
    for (const QJsonValueConstRef value : saved) {
        const QJsonObject object = value.toObject();
        const SavedPicture picture{.path = object.value(u"path").toString(),
                                   .size = object.value(u"size").toInteger(-1),
                                   .modified = object.value(u"modified").toInteger(-1),
                                   .kept = object.value(u"kept").toBool()};
        if (picture.path.startsWith(u'/') && picture.size >= 0 && picture.modified > 0) {
            result.append(picture);
        }
    }
    return result;
}

QByteArray savedPicturesToJson(const QList<SavedPicture>& pictures) {
    QJsonArray array;
    for (const SavedPicture& picture : pictures) {
        array.append(QJsonObject{{u"path"_s, picture.path},
                                 {u"size"_s, picture.size},
                                 {u"modified"_s, picture.modified},
                                 {u"kept"_s, picture.kept}});
    }
    return QJsonDocument(array).toJson(QJsonDocument::Compact);
}

Tidy tidyPicture(const SavedPicture& picture, const std::optional<PictureNow>& file, qint64 now,
                 int days) {
    if (!file || !file->plainFile || file->size != picture.size ||
        file->modified != picture.modified) {
        return Tidy::Forget;
    }
    constexpr qint64 kDay = 24LL * 60 * 60 * 1000;
    return !picture.kept && days > 0 && now - picture.modified >= days * kDay ? Tidy::Trash
                                                                              : Tidy::Leave;
}

} // namespace daylayer::core
