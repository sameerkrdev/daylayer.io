// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <cstdint>

// Reading text and codes in pictures with Tesseract and zbarimg: their arguments and their answers
// (AI-001 to AI-005, AI-016). What is read in a picture was written by anyone: it is only data.
namespace daylayer::core {

// A QR code or barcode.
struct PictureCode {
    QString kind; // As zbarimg names it, such as "QR-Code" or "EAN-13".
    QString text;
};

// How Tesseract looks at a picture.
enum class PageLayout : std::uint8_t {
    Automatic, // Columns and paragraphs.
    OneBlock,  // For a word or line on its own, which Automatic often misses.
};

// Arguments for `tesseract`, which gets the picture on its standard input and writes the text to
// its standard output. No file is made.
[[nodiscard]] QStringList textArguments(const QStringList& languages, PageLayout layout);
// The language codes in what `tesseract --list-langs` wrote, without those that are no language.
[[nodiscard]] QStringList installedLanguages(const QString& listed);
// The languages to read with: those of `chosen` ("eng+deu") that are installed. When none is, that
// of the system (`system`, such as "deu") and English, or else the first one installed.
[[nodiscard]] QStringList readingLanguages(const QString& chosen, const QStringList& installed,
                                           const QString& system);
// "deu" as "German", in English; the code itself when it is not known.
[[nodiscard]] QString textLanguageName(const QString& code);
// Tesseract's text without page breaks, spaces at line ends and runs of empty lines.
[[nodiscard]] QString cleanReading(const QString& text);
[[nodiscard]] int wordCount(const QString& text);

// Arguments for `zbarimg`, which gets a PNG on its standard input.
[[nodiscard]] QStringList codeArguments();
// The codes in what `zbarimg --xml` wrote, each once.
[[nodiscard]] QList<PictureCode> readCodes(const QByteArray& xml);
// The web address that a code is, or an invalid one: only http and https count.
[[nodiscard]] QUrl codeLink(const QString& text);

} // namespace daylayer::core
