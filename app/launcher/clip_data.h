// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "clipboard_history.h"

#include <QByteArray>
#include <QFile>
#include <QString>
#include <QUrl>

#include <optional>

namespace daylayer::app {

// A clip as Companion::pasteThis() takes it.
struct ClipData {
    QString type;
    QByteArray data;
};

// Nothing when its picture cannot be read any more.
[[nodiscard]] inline std::optional<ClipData> clipData(const Clip& clip) {
    if (!clip.image.isEmpty()) {
        QFile file(clip.image);
        if (!file.open(QIODevice::ReadOnly)) {
            return std::nullopt;
        }
        return ClipData{.type = QStringLiteral("image/png"), .data = file.readAll()};
    }
    if (clip.files) {
        QByteArray uris;
        for (const QString& path : clip.text.split(u'\n')) {
            uris += QUrl::fromLocalFile(path).toEncoded() + "\r\n";
        }
        return ClipData{.type = QStringLiteral("text/uri-list"), .data = uris};
    }
    return ClipData{.type = QStringLiteral("text/plain;charset=utf-8"), .data = clip.text.toUtf8()};
}

} // namespace daylayer::app
