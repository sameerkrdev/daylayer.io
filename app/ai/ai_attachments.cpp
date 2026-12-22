// SPDX-License-Identifier: GPL-3.0-or-later
// What goes along with a message (AI-080 to AI-084): files, pictures, notes, clips, events,
// selected text and the screen. It waits as a card that the user can take away again, and is sent
// with the message only. Pictures are kept in memory and never saved.
#include "ai/ai.h"
#include "ai/ai_parts.h"
#include "platform/linux/portal.h"
#include "vision/picture_reader.h"

#include <QBuffer>
#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QLocale>
#include <QMimeData>
#include <QQuickWindow>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kMaxFile = 20'000'000;
constexpr qint64 kMaxTextFile = 2'000'000;
constexpr int kMostSide = 1568;            // Pixels; more is of no use to the models.
constexpr qsizetype kLargePng = 1'500'000; // Bytes; a JPEG is sent instead.
constexpr int kJpegQuality = 85;

// The picture as it is sent.
QByteArray encoded(QImage picture) {
    if (std::max(picture.width(), picture.height()) > kMostSide) {
        picture =
            picture.scaled(kMostSide, kMostSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    const auto as = [&picture](const char* format, int quality) {
        QByteArray data;
        QBuffer buffer(&data);
        buffer.open(QIODevice::WriteOnly);
        return picture.save(&buffer, format, quality) ? data : QByteArray();
    };
    QByteArray data = as("PNG", -1);
    if (data.size() > kLargePng) {
        picture = picture.convertToFormat(QImage::Format_RGB32);
        data = as("JPEG", kJpegQuality);
    }
    return data;
}

} // namespace

QString attachmentIcon(const QString& kind) {
    if (kind == u"picture") {
        return u"image"_s;
    }
    if (kind == u"screen") {
        return u"monitor"_s;
    }
    if (kind == u"note") {
        return u"note"_s;
    }
    if (kind == u"clip") {
        return u"clipboard"_s;
    }
    if (kind == u"event") {
        return u"calendar"_s;
    }
    return u"text"_s;
}

QVariantList Ai::attached(const QString& id) const {
    const auto choice = choose(modelOf(m_chats.value(id)));
    const bool sees = choice && infoOf(*choice).sees.value_or(false);
    QVariantList result;
    for (const Draft& draft : m_drafts.value(id)) {
        QString details = draft.size;
        if (!draft.item.picture.isEmpty() && !sees) {
            if (draft.reading) {
                details = tr("Reading its text...");
            } else if (!draft.problem.isEmpty()) {
                details = draft.problem;
            } else {
                details = draft.item.text.isEmpty()
                              ? tr("The model cannot see it, and no text was found in it")
                              : tr("The model cannot see it: only the text in it goes along");
            }
        }
        result.append(QVariantMap{{u"title"_s, draft.item.title},
                                  {u"icon"_s, attachmentIcon(draft.item.kind)},
                                  {u"details"_s, details},
                                  {u"text"_s, sees && !draft.item.picture.isEmpty()
                                                  ? QString()
                                                  : draft.item.text.left(kShownText)}});
    }
    return result;
}

void Ai::detach(const QString& id, int index) {
    const auto drafts = m_drafts.find(id);
    if (drafts != m_drafts.end() && index >= 0 && index < drafts->size()) {
        drafts->removeAt(index);
        emit attachmentsChanged(id);
    }
}

void Ai::attach(const QString& id, core::AiAttachment attachment) {
    if (!m_chats.contains(id)) {
        return;
    }
    if (m_drafts.value(id).size() >= core::kMostAttachments) {
        emit message(tr("No more than %1 things fit to one message.").arg(core::kMostAttachments));
        return;
    }
    if (attachment.text.trimmed().isEmpty() && attachment.picture.isEmpty()) {
        emit message(tr("There is nothing in it to attach."));
        return;
    }
    const QLocale locale;
    const qsizetype all = attachment.text.size();
    attachment.text = core::fittingText(attachment.text);
    attachment.title = attachment.title.simplified();
    QString size;
    if (!attachment.picture.isEmpty()) {
        size = tr("Picture, %1").arg(locale.formattedDataSize(attachment.picture.size()));
    } else if (all > attachment.text.size()) {
        size = tr("The first %1 of %2 characters")
                   .arg(locale.toString(attachment.text.size()), locale.toString(all));
    } else {
        size = tr("%1 characters").arg(locale.toString(all));
    }
    m_drafts[id].append({.item = std::move(attachment), .size = size});
    emit attachmentsChanged(id);
    readPictures(id);
}

// For a model that cannot see: what is written in the pictures, read on this computer (AI-083).
void Ai::readPictures(const QString& id) {
    const auto choice = choose(modelOf(m_chats.value(id)));
    if (!choice || infoOf(*choice).sees.value_or(false) || !m_drafts.contains(id)) {
        return;
    }
    for (Draft& draft : m_drafts[id]) {
        if (draft.item.picture.isEmpty() || draft.reading || !draft.item.text.isEmpty() ||
            !draft.problem.isEmpty()) {
            continue;
        }
        draft.reading = true;
        readPicture(QImage::fromData(draft.item.picture), this,
                    [this, id, picture = draft.item.picture](const Reading& reading) {
                        const auto drafts = m_drafts.find(id);
                        if (drafts == m_drafts.end()) {
                            return; // Sent or closed meanwhile.
                        }
                        for (Draft& waiting : *drafts) {
                            if (waiting.reading && waiting.item.picture == picture) {
                                waiting.reading = false;
                                waiting.item.text = core::fittingText(reading.text);
                                if (reading.text.isEmpty() &&
                                    reading.missing.contains(u"tesseract"_s)) {
                                    waiting.problem = tr("The model cannot see it, and reading its "
                                                         "text needs the program tesseract");
                                }
                                break;
                            }
                        }
                        emit attachmentsChanged(id);
                    });
    }
    emit attachmentsChanged(id);
}

void Ai::attachUrls(const QString& id, const QList<QUrl>& urls) {
    for (const QUrl& url : urls) {
        const QFileInfo info(url.toLocalFile());
        const QString name = info.fileName();
        QFile file(info.filePath());
        if (!url.isLocalFile() || !info.isFile() || info.size() > kMaxFile ||
            !file.open(QIODevice::ReadOnly)) {
            emit message(tr("“%1” is not a file of at most 20 MB that can be read.").arg(name));
            continue;
        }
        const QByteArray data = file.readAll();
        QBuffer buffer;
        buffer.setData(data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        reader.setAutoTransform(true);
        // An SVG is text that a model can read.
        if (reader.canRead() && !reader.format().startsWith("svg")) {
            attach(id, {.kind = u"picture"_s,
                        .title = name,
                        .text = {},
                        .picture = encoded(reader.read())});
            continue;
        }
        const auto text = data.size() <= kMaxTextFile ? core::textIn(data) : std::nullopt;
        if (!text) {
            emit message(
                tr("“%1” is neither a picture nor a text file of at most 2 MB.").arg(name));
            continue;
        }
        attach(id, {.kind = u"file"_s, .title = name, .text = *text});
    }
}

void Ai::attachFile(const QString& id) {
    m_waiting = id; // The palette closes when the file chooser gets the keyboard.
    platform::chooseFile(
        this, tr("Attach a file"), false, [this, id](const QUrl& url) { attachUrls(id, {url}); },
        [this, id] { showAgain(id); });
}

bool Ai::attachCopiedPicture(const QString& id) {
    const QMimeData* copied = QGuiApplication::clipboard()->mimeData();
    // Text with a picture of itself, as office programs copy it, is pasted as text.
    if (copied == nullptr || !copied->hasImage() || copied->hasText()) {
        return false;
    }
    const QImage picture = QGuiApplication::clipboard()->image();
    if (picture.isNull()) {
        return false;
    }
    attach(id, {.kind = u"picture"_s,
                .title = tr("Copied picture"),
                .text = {},
                .picture = encoded(picture)});
    return true;
}

bool Ai::attachSelection(const QString& id) {
    const QClipboard* clipboard = QGuiApplication::clipboard();
    const QString text =
        clipboard->supportsSelection() ? clipboard->text(QClipboard::Selection) : QString();
    if (text.trimmed().isEmpty()) {
        emit message(tr("No text is selected in any app."));
        return false;
    }
    attach(id, {.kind = u"selection"_s, .title = tr("Selected text"), .text = text});
    return true;
}

QVariantList Ai::offers(const QString& kind, const QString& query) {
    m_offers = m_findOffers ? m_findOffers(kind, query) : QList<Offer>();
    QVariantList result;
    for (const Offer& offer : std::as_const(m_offers)) {
        result.append(QVariantMap{{u"title"_s, offer.title}, {u"details"_s, offer.details}});
    }
    return result;
}

void Ai::attachOffer(const QString& id, int index) {
    if (index < 0 || index >= m_offers.size()) {
        return;
    }
    core::AiAttachment item = m_offers.at(index).make();
    if (!item.picture.isEmpty()) {
        item.picture = encoded(QImage::fromData(item.picture));
    }
    attach(id, item);
}

void Ai::attachScreen(const QString& id, const QString& what) {
    if (m_chats.contains(id) && m_waiting.isEmpty()) {
        m_waiting = id;
        emit screenWanted(what);
    }
}

void Ai::takeScreen(const QImage& picture, const QString& title, const QString& problem) {
    const QString id = m_waiting;
    if (!picture.isNull()) {
        // Not even its text is saved with the chat.
        attach(id, {.kind = u"screen"_s,
                    .title = title,
                    .text = {},
                    .picture = encoded(picture),
                    .keep = false});
    }
    showAgain(id);
    if (!problem.isEmpty()) {
        emit message(problem);
    }
}

void Ai::showAgain(const QString& id) {
    if (m_waiting != id) {
        return;
    }
    if (m_window != nullptr && m_window->property("chatId").toString() == id) {
        m_window->show();
        m_window->raise();
        m_window->requestActivate();
    } else if (m_chats.contains(id)) {
        emit quickWanted(id);
    }
    m_waiting.clear();
}

} // namespace daylayer::app
