// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "palette_item.h"

#include <QString>
#include <QVariantMap>

// What PalettePreview.qml shows: {title, image (a URL), text, details, metadata, large, full}.
// metadata: [{label, value}] about a file, such as Size and Modified.
namespace daylayer::app::preview {

// A look at a row: the file it stands for, or its text.
[[nodiscard]] QVariantMap of(const PaletteItem& item);
// The picture that the file manager made of a file (a PDF page, a video frame); empty if none.
[[nodiscard]] QString thumbnailFile(const QString& path);
// A text in large letters.
[[nodiscard]] QVariantMap largeText(const QString& text);
// A text to read and scroll, in all of the palette.
[[nodiscard]] QVariantMap fullText(const QString& title, const QString& text,
                                   const QString& details = {});
// A text as a QR code, to read with a phone. Empty when it is too long for one.
[[nodiscard]] QVariantMap qrCode(const QString& text);

} // namespace daylayer::app::preview
