// SPDX-License-Identifier: GPL-3.0-or-later
// What goes in and out of a page: copies in other formats, the preview, pictures and emoji. See
// notes.h.
#include "ai/answer_html.h"
#include "core/notes/note_kind.h"
#include "core/notes/note_text.h"
#include "launcher/launch.h"
#include "notes.h"
#include "platform/linux/portal.h"

#include <QAbstractTextDocumentLayout>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QMimeData>
#include <QPainter>
#include <QPalette>
#include <QQuickWindow>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextDocument>
#include <QtMath>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

QString pictureLink(const QUrl& file) {
    QString name = QFileInfo(file.toLocalFile()).completeBaseName();
    name.remove(u'[').remove(u']');
    QString link = file.toString(QUrl::FullyEncoded);
    link.replace(u'(', u"%28"_s).replace(u')', u"%29"_s);
    return u"![%1](%2)"_s.arg(name, link);
}

} // namespace

QString Notes::contentAs(const QString& format) const {
    const bool markdown = m_kind != core::NoteKind::Plain && m_kind != core::NoteKind::Code &&
                          m_kind != core::NoteKind::Json;
    if (format == u"md" || (format == u"txt" && !markdown)) {
        return m_text;
    }
    if (!markdown) {
        return u"<!DOCTYPE html>\n<meta charset=\"utf-8\">\n<pre>"_s + m_text.toHtmlEscaped() +
               u"</pre>\n"_s;
    }
    if (format == u"txt") {
        return core::plainNote(m_text);
    }
    QTextDocument document;
    // HTML in the note is shown as text, not taken over.
    document.setMarkdown(m_text, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownNoHTML) |
                                     QTextDocument::MarkdownDialectGitHub);
    document.setMetaInformation(QTextDocument::DocumentTitle, title());
    return document.toHtml();
}

void Notes::copyAs(const QString& format) {
    const QString content = contentAs(format);
    if (format == u"html") {
        auto* data = new QMimeData; // The clipboard owns it.
        data->setHtml(content);
        data->setText(content);
        QGuiApplication::clipboard()->setMimeData(data);
    } else {
        QGuiApplication::clipboard()->setText(content);
    }
    setMessage(tr("Copied."));
}

void Notes::copySlide(int position) {
    constexpr int kWidth = 760;
    constexpr int kEdge = 60;
    constexpr int kScale = 2; // Sharp on any screen.
    constexpr int kMostHeight = 8000;
    constexpr int kText = 18; // Pixels.
    const QString text = core::noteSlide(m_text, position);
    if (text.isEmpty()) {
        setMessage(tr("There is nothing to copy here."));
        return;
    }
    QTextDocument document;
    QFont font = QGuiApplication::font();
    font.setPixelSize(kText);
    document.setDefaultFont(font);
    document.setBaseUrl(QUrl::fromLocalFile(
        outsidePath().isEmpty() ? path(file()) : outsidePath())); // Pictures beside the notes.
    // HTML is shown as text. The document loads local pictures only, nothing from the web.
    document.setMarkdown(text, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownNoHTML) |
                                   QTextDocument::MarkdownDialectGitHub);
    document.setTextWidth(kWidth);
    const int height = qCeil(document.size().height());
    if (height > kMostHeight) {
        setMessage(tr("That is too long for a picture. Set the parts apart with lines of ---."));
        return;
    }
    QImage image(QSize(kWidth + (2 * kEdge), height + (2 * kEdge)) * kScale, QImage::Format_RGB32);
    image.fill(Qt::white);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(kScale, kScale);
    painter.translate(kEdge, kEdge);
    QAbstractTextDocumentLayout::PaintContext context;
    context.palette.setColor(QPalette::Text, Qt::black); // The dark look's text is white.
    document.documentLayout()->draw(&painter, context);
    painter.end();
    QGuiApplication::clipboard()->setImage(image);
    setMessage(tr("Copied as a picture."));
}

void Notes::exportAs(const QString& format) {
    // Saves the page and names it. Another file is copied with the changes it has here.
    if (!leave() || m_tabs.current().isNew()) {
        return;
    }
    const QDir downloads(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    const QString name =
        QFileInfo(outsidePath().isEmpty() ? file() : outsidePath()).completeBaseName();
    const QString own = core::noteEnding(outsidePath().isEmpty() ? file() : outsidePath());
    // "md" means the file as it is, also for one that is no Markdown.
    const QString ending = format == u"md" && !own.isEmpty() ? own : format;
    QString path = downloads.filePath(name + u'.' + ending);
    for (int number = 2; QFileInfo::exists(path); ++number) {
        path = downloads.filePath(u"%1 %2.%3"_s.arg(name).arg(number).arg(ending));
    }
    const QByteArray bytes = contentAs(format).toUtf8();
    QSaveFile file(path);
    const bool saved = downloads.mkpath(u"."_s) && file.open(QIODevice::WriteOnly) &&
                       file.write(bytes) == bytes.size() && file.commit();
    setMessage((saved ? tr("Saved %1") : tr("Could not write %1.")).arg(path));
}

QString Notes::preview(const QColor& link) const {
    return answerHtml(m_text, link);
}

void Notes::openAddress(const QString& address) {
    const QUrl url(address);
    if (url.scheme() == u"https" || url.scheme() == u"http" || url.scheme() == u"mailto") {
        setMessage(launch::open(url));
    }
}

QVariantList Notes::emoji(const QString& word, int most) {
    if (m_emoji.isEmpty()) {
        QFile file(u":/daylayer/emoji.tsv"_s);
        if (file.open(QIODevice::ReadOnly)) {
            m_emoji = QString::fromUtf8(file.readAll()).split(u'\n', Qt::SkipEmptyParts);
        }
    }
    // Names that start with the word first, then any name or search word that does.
    QVariantList first;
    QVariantList others;
    const QString start = word.toLower();
    for (const QString& line : std::as_const(m_emoji)) {
        const QStringList fields = line.split(u'\t');
        if (fields.size() < 3 || fields.at(2) == u"symbol") {
            continue;
        }
        const QVariantMap one{{u"text"_s, fields.at(0)}, {u"name"_s, fields.at(1)}};
        if (fields.at(1).startsWith(start, Qt::CaseInsensitive)) {
            first.append(one);
        } else if ((u' ' + fields.at(1) + u' ' + fields.at(2))
                       .contains(u' ' + start, Qt::CaseInsensitive)) {
            others.append(one);
        }
        if (first.size() >= most) {
            break;
        }
    }
    first << others;
    return first.first(std::min<qsizetype>(first.size(), most));
}

bool Notes::pastePicture() {
    const QMimeData* data = QGuiApplication::clipboard()->mimeData();
    if (data == nullptr) {
        return false;
    }
    if (data->hasUrls()) {
        return addPictures(data->urls());
    }
    if (!data->hasImage() || data->hasText()) {
        return false; // Office programs add a picture of the text they copy.
    }
    const auto picture = qvariant_cast<QImage>(data->imageData());
    const QString name = u"picture-"_s +
                         QDateTime::currentDateTime().toString(u"yyyy-MM-dd-HHmmss-zzz"_s) +
                         u".png"_s;
    const QString folder = m_store.folder() + u"/pictures"_s;
    if (picture.isNull() || !QDir().mkpath(folder) || !picture.save(folder + u'/' + name)) {
        setMessage(tr("Could not write to %1.").arg(folder));
        return true;
    }
    if (!outsidePath().isEmpty()) {
        emit insertWanted(pictureLink(QUrl::fromLocalFile(folder + u'/' + name)));
        return true;
    }
    // As other programs look for it too: from the folder that the page is in.
    const QString up = u"../"_s.repeated(file().count(u'/'));
    emit insertWanted(u"![%1](%2pictures/%3)"_s.arg(tr("Picture"), up, name));
    return true;
}

bool Notes::addPictures(const QList<QUrl>& urls) {
    static const QStringList kinds{u"png"_s, u"jpg"_s, u"jpeg"_s, u"gif"_s, u"webp"_s, u"bmp"_s};
    QStringList links;
    for (const QUrl& url : urls) {
        if (url.isLocalFile() && kinds.contains(QFileInfo(url.toLocalFile()).suffix().toLower())) {
            links << pictureLink(url);
        }
    }
    if (links.isEmpty()) {
        return false;
    }
    emit insertWanted(links.join(u'\n'));
    return true;
}

void Notes::choosePicture() {
    platform::chooseFile(
        this, tr("Add a picture"), false,
        [this](const QUrl& url) { emit insertWanted(pictureLink(url)); },
        [this] {
            if (!m_window.isNull()) {
                m_window->requestActivate();
            }
        });
}

void Notes::openFile(const QUrl& url) {
    if (m_images.contains(url)) {
        setMessage(launch::open(url));
    }
}

void Notes::showInFolder() {
    if (!outsidePath().isEmpty()) {
        setMessage(launch::showInFolder(outsidePath()));
    } else if (flush() && !file().isEmpty()) {
        setMessage(launch::showInFolder(m_store.path(file())));
    }
}

} // namespace daylayer::app
