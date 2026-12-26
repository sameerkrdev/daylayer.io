// SPDX-License-Identifier: GPL-3.0-or-later
// The tabs of the notes window (NOT-004), the drafts, and text files outside the notes folder
// (NOT-003), which are only written when the user saves them.
#include "core/ai/private_file.h"
#include "core/notes/note_pages.h"
#include "notes.h"
#include "platform/linux/portal.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQuickWindow>
#include <QStandardPaths>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kLargest = qint64{4} << 20;

QString draftFolder() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           u"/daylayer/note-drafts"_s;
}

} // namespace

QString Notes::draftPath(const QString& draft) {
    return draftFolder() + u'/' + draft;
}

// Writes the text that is not in its file yet to a file only the user can read.
bool Notes::keepDraft() {
    if (!m_unsaved || m_inexact) {
        return true;
    }
    m_save.stop();
    core::NoteTab& tab = m_tabs.current();
    const QString draft = tab.draft.isEmpty() ? core::newDraftName() : tab.draft;
    core::makePrivateFolder(draftFolder());
    if (!core::writePrivateFile(draftPath(draft), m_text.toUtf8())) {
        setMessage(tr("Your changes could not be kept in %1.").arg(draftFolder()), true);
        return false;
    }
    if (tab.draft.isEmpty()) {
        tab.draft = draft;
        remember();
    }
    return true;
}

void Notes::dropDraft() {
    core::NoteTab& tab = m_tabs.current();
    if (tab.draft.isEmpty()) {
        return;
    }
    const QString path = draftPath(tab.draft);
    tab.draft.clear();
    remember(); // First, so that no tab ever names a draft that is gone.
    QFile::remove(path);
}

QVariantList Notes::tabs() const {
    QVariantList result;
    for (qsizetype at = 0; at < m_tabs.all().size(); ++at) {
        const core::NoteTab& tab = m_tabs.all().at(at);
        const bool open = at == m_tabs.at();
        QString name = open ? title() : QString();
        QString sign = open ? icon() : QString();
        if (!open && !tab.path.isEmpty()) {
            name = QFileInfo(tab.path).fileName();
        } else if (!open) {
            // As it was read last. A list that is too old has the name of the file.
            const auto note = std::ranges::find(m_notes, tab.file, &core::Note::file);
            const QString whole = note == m_notes.end() ? QString() : note->title;
            sign = core::noteIcon(whole);
            name = whole.sliced(sign.size()).trimmed();
        }
        if (name.isEmpty()) {
            name = tab.file.isEmpty() ? tr("New page")
                                      : QFileInfo(core::fileBase(tab.file)).fileName();
        }
        result.append(QVariantMap{{u"title"_s, name},
                                  {u"icon"_s, sign},
                                  {u"path"_s, tab.path.isEmpty() ? tab.file : tab.path},
                                  {u"unsaved"_s, !tab.draft.isEmpty() || (open && unsaved())}});
    }
    return result;
}

void Notes::afterTabs() {
    remember();
    emit changed();
}

void Notes::chooseTab(int index) {
    if (index == m_tabs.at() || index < 0 || index >= m_tabs.all().size() || !leave()) {
        return;
    }
    m_tabs.choose(index);
    load();
    if (!file().isEmpty()) {
        visit(file());
    }
    afterTabs();
}

void Notes::closeTab(int index) {
    if (index < 0 || index >= m_tabs.all().size()) {
        return;
    }
    if (index != m_tabs.at() && m_tabs.all().at(index).draft.isEmpty()) {
        closeNow(index);
        return;
    }
    chooseTab(index); // To see what is asked about.
    if (index != m_tabs.at()) {
        return;
    }
    if (outsidePath().isEmpty()) {
        // A page whose text could not be saved keeps its tab.
        if (flush() && leave()) {
            closeNow(index);
        }
        return;
    }
    autoSave();
    if (!m_unsaved) {
        closeNow(index);
        return;
    }
    ask(tr("Save the changes to %1?").arg(title()), tr("What you do not save is lost."),
        {{.id = u"save"_s, .title = tr("Save")},
         {.id = u"drop"_s, .title = tr("Don't save"), .danger = true}},
        [this](const QString& id, const QString& /*input*/) {
            if (id == u"save") {
                save();
            } else if (id == u"drop") {
                m_unsaved = false;
                m_save.stop();
                dropDraft();
            }
            if (!m_unsaved) { // Else there is another question, or a message.
                closeNow(tab());
            }
        });
}

void Notes::closeNow(int index) {
    const bool current = index == m_tabs.at();
    if (!current) {
        remember();
    }
    m_tabs.close(index);
    if (current) {
        load();
    }
    afterTabs();
}

void Notes::moveTab(int from, int to) {
    m_tabs.move(from, to);
    afterTabs();
}

void Notes::reopenTab() {
    if (leave() && m_tabs.reopen()) {
        load();
        afterTabs();
    }
}

void Notes::openOther() {
    platform::chooseFile(
        this, tr("Open a text file"), false,
        [this](const QUrl& url) { openPath(url.toLocalFile()); },
        [this] {
            if (!m_window.isNull()) {
                m_window->requestActivate();
            }
        });
}

void Notes::openPath(const QString& path) {
    const QFileInfo info(path);
    const QString real = info.canonicalFilePath();
    if (path.isEmpty() || !info.isFile()) {
        setMessage(tr("%1 is not a file.").arg(path));
        return;
    }
    const QString root = QFileInfo(m_store.folder()).canonicalFilePath();
    if (!root.isEmpty() && real.startsWith(root + u'/') && core::isNoteFile(real)) {
        open(real.sliced(root.size() + 1), true);
        return;
    }
    if (info.size() > kLargest) {
        setMessage(tr("%1 is too large to edit here. Files can have 4 MB.").arg(info.fileName()));
        return;
    }
    if (!core::readTextFile(real, kLargest)) {
        setMessage(tr("%1 is not a text file, or it cannot be read.").arg(info.fileName()));
        return;
    }
    if (!leave()) {
        return;
    }
    core::NoteTab wanted;
    wanted.path = real;
    if (const qsizetype at = m_tabs.find(wanted); at >= 0) {
        if (at == m_tabs.at()) {
            return;
        }
        m_tabs.choose(at);
    } else if (m_tabs.current().isNew() && !m_unsaved) {
        m_tabs.current() = wanted;
    } else {
        m_tabs.add(wanted);
    }
    load();
    afterTabs();
}

bool Notes::openDropped(const QList<QUrl>& urls) {
    static const QStringList pictures{u"png"_s, u"jpg"_s, u"jpeg"_s, u"gif"_s, u"webp"_s, u"bmp"_s};
    bool any = false;
    for (const QUrl& url : urls) {
        const QString path = url.toLocalFile();
        if (!path.isEmpty() && !pictures.contains(QFileInfo(path).suffix().toLower())) {
            openPath(path);
            any = true;
        }
    }
    return any;
}

void Notes::save() {
    if (outsidePath().isEmpty()) {
        if (flush() && !file().isEmpty()) {
            describe();
            setMessage(tr("Saved. Pages save themselves while you type."));
        }
        return;
    }
    if (m_inexact) {
        return;
    }
    const QString now = fileHash(outsidePath());
    if (now.isEmpty() || now == m_tabs.current().hash || now == m_refused) {
        writeOutside(m_disk.encoding);
        return;
    }
    ask(tr("%1 was changed by another program").arg(title()),
        tr("Saving puts your text in the place of what that program wrote."),
        {{.id = u"mine"_s, .title = tr("Save my text"), .danger = true},
         {.id = u"theirs"_s, .title = tr("Drop my changes and read the file"), .danger = true}},
        [this](const QString& id, const QString& /*input*/) {
            if (id == u"mine") {
                writeOutside(m_disk.encoding);
                return;
            }
            m_unsaved = false;
            dropDraft();
            load(m_view.position());
            afterTabs();
        });
}

// Writes the open file. Everything of it that was not edited stays as it was, byte for byte.
void Notes::writeOutside(core::TextEncoding encoding) {
    core::NoteTab& tab = m_tabs.current();
    const QString text =
        m_text.isValidUtf16() ? m_text : QString::fromUtf8(m_text.toUtf8()); // See flush().
    const QString raw = core::withLineEnds(m_disk.raw, text);
    const std::optional<QByteArray> bytes = core::encodeText(raw, encoding);
    if (!bytes) {
        ask(tr("Save %1 as UTF-8?").arg(title()),
            tr("The text has characters that %1, which the file is in, does not have.")
                .arg(core::encodingName(encoding)),
            {{.id = u"utf8"_s, .title = tr("Save as UTF-8")}},
            [this](const QString& /*id*/, const QString& /*input*/) {
                writeOutside(core::TextEncoding::Utf8);
            });
        return;
    }
    if (!core::writeWhole(tab.path, *bytes)) {
        keepDraft();
        setMessage(tr("Could not write to %1. Your changes are kept.").arg(tab.path), true);
        return;
    }
    m_save.stop();
    m_disk = {.raw = raw, .text = text, .encoding = encoding};
    m_base = text;
    m_unsaved = false;
    m_refused.clear();
    tab.hash = fileHash(tab.path);
    dropDraft();
    watch();
    describe();
    setMessage(tr("Saved."));
}

// Saves the open file without a question. Where that needs one (another program changed the file,
// it is gone, or its encoding lacks a character), only the draft is written. False when the text
// can be kept nowhere.
bool Notes::autoSave() {
    if (!m_unsaved) {
        return true;
    }
    const core::NoteTab& tab = m_tabs.current();
    const QString now = fileHash(tab.path);
    if (m_inexact || !m_question.isEmpty() || now.isEmpty() || now != tab.hash ||
        !core::encodeText(core::withLineEnds(m_disk.raw, m_text), m_disk.encoding)) {
        return keepDraft();
    }
    writeOutside(m_disk.encoding);
    if (!m_unsaved) {
        setMessage({}); // "Saved." after every word would be in the way.
    }
    return !m_unsaved || !tab.draft.isEmpty();
}

void Notes::saveAs() {
    if (m_inexact) {
        return;
    }
    // What is written is the text of now, whatever is open when the user has chosen.
    const QString from = outsidePath();
    const QString text = m_text;
    const core::TextFile disk = m_disk;
    QString name = QFileInfo(from.isEmpty() ? file() : from).fileName();
    if (name.isEmpty()) {
        const QString base = core::pageFileName(title());
        name = (base.isEmpty() ? tr("Text") : base) + u'.' + m_tabs.current().ending;
    }
    const auto write = [this, from, text, disk](const QUrl& url) {
        const QString path = url.toLocalFile();
        const QString raw = core::withLineEnds(disk.raw, text);
        const std::optional<QByteArray> bytes = core::encodeText(raw, disk.encoding);
        if (path.isEmpty() || !core::writeWhole(path, bytes ? *bytes : raw.toUtf8())) {
            setMessage(tr("Could not write to %1.").arg(path));
            return;
        }
        if (!from.isEmpty() && outsidePath() == from && m_text == text) {
            m_unsaved = false; // The tab goes over to the new file.
            m_save.stop();
            dropDraft();
            m_tabs.current() = core::NoteTab();
        }
        touch();
        if (outsidePath() == path) { // There is more text by now, which is not saved yet.
            m_disk = {.raw = raw, .text = text, .encoding = disk.encoding};
            m_tabs.current().hash = fileHash(path);
        } else {
            openPath(path);
        }
    };
    const QString folder = from.isEmpty()
                               ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                               : QFileInfo(from).path();
    platform::chooseSaveFile(this, tr("Save as"), name, folder, write, [this] {
        if (!m_window.isNull()) {
            m_window->requestActivate();
        }
    });
}

// Another program wrote the open file.
void Notes::outsideChanged() {
    core::NoteTab& tab = m_tabs.current();
    const QString now = fileHash(tab.path);
    if (now == tab.hash || now == m_refused || !m_question.isEmpty()) {
        return;
    }
    if (now.isEmpty()) {
        tab.hash.clear();
        m_unsaved = true; // The text is only here now.
        keepDraft();
        setMessage(tr("This file is gone. Save writes it again."), true);
        return;
    }
    if (!m_unsaved) {
        load(m_view.position());
        setMessage(tr("Another program changed this file. This is how it is now."));
        return;
    }
    ask(tr("%1 was changed by another program").arg(title()),
        tr("You have changes too. The file is not touched before you save."),
        {{.id = u"mine"_s, .title = tr("Keep my text")},
         {.id = u"theirs"_s, .title = tr("Drop my changes and read the file"), .danger = true}},
        [this, now](const QString& id, const QString& /*input*/) {
            if (id == u"mine") {
                m_refused = now;
                return;
            }
            m_unsaved = false;
            dropDraft();
            load(m_view.position());
            afterTabs();
        });
}

} // namespace daylayer::app
