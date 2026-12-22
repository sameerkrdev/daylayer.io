// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/vision/picture_text.h"

#include <QImage>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

class QObject;

// Reads the text (Tesseract) and the QR codes and barcodes (zbarimg) in a picture (AI-001, AI-016).
// Both programs are optional and run on this computer. They get the picture through a pipe, so no
// file is made of it.
namespace daylayer::app {

struct Reading {
    QString text;
    QList<core::PictureCode> codes;
    QStringList missing; // The programs that are not installed.
    QString problem;     // For the user; empty when it worked.

    // Only text, to put on the clipboard right away. A code is shown first: the user must see
    // what it says.
    [[nodiscard]] bool onlyText() const { return codes.isEmpty() && !text.isEmpty(); }
    [[nodiscard]] bool isEmpty() const { return codes.isEmpty() && text.isEmpty(); }
};

using ReadingDone = std::function<void(const Reading&)>;

// Tesseract and zbarimg, those of them that are not installed.
[[nodiscard]] QStringList missingReaders();

void readPicture(const QImage& picture, QObject* context, const ReadingDone& done);
void readPictureFile(const QString& path, QObject* context, const ReadingDone& done);
// Only the text, slowly and once, for TextIndex.
void indexPictureFile(const QString& path, QObject* context, const ReadingDone& done);

} // namespace daylayer::app
