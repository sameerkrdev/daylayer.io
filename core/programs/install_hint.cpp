// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/programs/install_hint.h"

#include <QHash>
#include <QStringList>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

struct Packages {
    QString debian;
    QString fedora;
    QString arch;
};

} // namespace

QString installCommand(const QString& program, const QString& osRelease) {
    // shortcut: only the programs that Daylayer looks for, on three families of distributions; the
    // interface shows the program's name on the others.
    static const QHash<QString, Packages> kPackages{
        {u"tesseract"_s,
         {.debian = u"tesseract-ocr"_s,
          .fedora = u"tesseract"_s,
          .arch = u"tesseract tesseract-data-eng"_s}},
        {u"zbarimg"_s, {.debian = u"zbar-tools"_s, .fedora = u"zbar"_s, .arch = u"zbar"_s}},
        {u"whisper-cli"_s, {.debian = u"whisper.cpp"_s, .fedora = u"whisper-cpp"_s, .arch = {}}},
        {u"bwrap"_s,
         {.debian = u"bubblewrap"_s, .fedora = u"bubblewrap"_s, .arch = u"bubblewrap"_s}},
        {u"pw-record"_s,
         {.debian = u"pipewire-bin"_s, .fedora = u"pipewire-utils"_s, .arch = u"pipewire"_s}},
        {u"pdftotext"_s,
         {.debian = u"poppler-utils"_s, .fedora = u"poppler-utils"_s, .arch = u"poppler"_s}},
        {u"pdftoppm"_s,
         {.debian = u"poppler-utils"_s, .fedora = u"poppler-utils"_s, .arch = u"poppler"_s}},
        {u"gs"_s,
         {.debian = u"ghostscript"_s, .fedora = u"ghostscript"_s, .arch = u"ghostscript"_s}},
        {u"ffmpeg"_s, {.debian = u"ffmpeg"_s, .fedora = u"ffmpeg-free"_s, .arch = u"ffmpeg"_s}},
        {u"yt-dlp"_s, {.debian = u"yt-dlp"_s, .fedora = u"yt-dlp"_s, .arch = u"yt-dlp"_s}},
        {u"gallery-dl"_s,
         {.debian = u"gallery-dl"_s, .fedora = u"gallery-dl"_s, .arch = u"gallery-dl"_s}},
        {u"unzip"_s, {.debian = u"unzip"_s, .fedora = u"unzip"_s, .arch = u"unzip"_s}}};
    if (program == u"argos-translate") { // Of PyPI, in no distribution.
        return u"pipx install argostranslate"_s;
    }
    if (program == u"tinyasr") { // Needs Python 3.12.
        return u"pipx install tinyasr"_s;
    }
    QStringList family;
    for (const QString& line : osRelease.split(u'\n')) {
        if (line.startsWith(u"ID="_s) || line.startsWith(u"ID_LIKE="_s)) {
            family += line.section(u'=', 1).remove(u'"').trimmed().split(u' ');
        }
    }
    const Packages packages = kPackages.value(program);
    if (family.contains(u"debian"_s) && !packages.debian.isEmpty()) {
        return u"sudo apt install "_s + packages.debian;
    }
    if (family.contains(u"fedora"_s) && !packages.fedora.isEmpty()) {
        return u"sudo dnf install "_s + packages.fedora;
    }
    if (family.contains(u"arch"_s) && !packages.arch.isEmpty()) {
        return u"sudo pacman -S "_s + packages.arch;
    }
    return {};
}

} // namespace daylayer::core
