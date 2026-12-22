// SPDX-License-Identifier: GPL-3.0-or-later
// Which chat comes up (AI-160, AI-161, AI-171), words for a running answer (AI-162), and what fills
// the message box: dictation (AI-166), commands (AI-173) and the palette (AI-172).
#include "ai/ai.h"
#include "ai/ai_parts.h"
#include "core/ai/chat_habits.h"
#include "core/palette/snippet.h"
#include "preferences.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMetaObject>
#include <QQuickWindow>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMostToWorkOn = 100'000;

} // namespace

QString textToWorkOn() {
    const QClipboard* clipboard = QGuiApplication::clipboard();
    QString text;
    if (clipboard->supportsSelection()) {
        text = clipboard->text(QClipboard::Selection);
    }
    return (text.trimmed().isEmpty() ? clipboard->text() : text).left(kMostToWorkOn);
}

QList<core::Chat> Ai::keptChats() const {
    QList<core::Chat> kept;
    for (const core::Chat& chat : std::as_const(m_chats)) {
        if (!m_passing.contains(chat.id)) {
            kept.append(chat);
        }
    }
    return kept;
}

QString Ai::shownInWindow() const {
    return m_window.isNull() ? QString() : m_window->property("chatId").toString();
}

bool Ai::isInWindow(const QString& id) const {
    return !m_window.isNull() && m_window->isVisible() && shownInWindow() == id;
}

QString Ai::chatForWindow() {
    const int minutes = preferences::aiNewChatAfter();
    // An open window keeps its chat.
    QString shown = shownInWindow();
    if (minutes != 0 && m_chats.contains(shown) && !m_chats.value(shown).deleted.isValid()) {
        return shown;
    }
    const QString last = core::chatToGoOnWith(keptChats(), QDateTime::currentDateTime(), minutes);
    return last.isEmpty() ? newChat({}) : last;
}

QString Ai::openQuick() {
    loadChats();
    const QString last = core::chatToGoOnWith(keptChats(), QDateTime::currentDateTime(),
                                              preferences::aiNewChatAfter());
    return last.isEmpty() ? newQuickChat() : last;
}

QString Ai::recentChat(const QString& id, int step) {
    loadChats();
    // An AI command's answer is not kept: stepping away would lose it.
    if (m_passing.contains(id) && !m_chats.value(id).turns.isEmpty()) {
        return {};
    }
    return core::chatBeside(keptChats(), id, step);
}

void Ai::archiveOld() {
    const QStringList old = core::chatsToArchive(keptChats(), QDateTime::currentDateTime(),
                                                 preferences::aiArchiveAfter());
    for (const QString& id : old) {
        if (!m_answers.contains(id) && id != shownInWindow()) {
            setArchived(id, true);
        }
    }
}

void Ai::markUnread(const QString& id) {
    const auto chat = m_chats.find(id);
    if (chat != m_chats.end() && !chat->turns.isEmpty() && !chat->unread) {
        chat->unread = true;
        save(*chat);
        change();
    }
}

bool Ai::steer(const QString& id, const QString& text) {
    if (!text.trimmed().isEmpty() && !send(id, text)) {
        return false;
    }
    // A summary is not an answer: the message waits for the one that follows it.
    if (m_queue.contains(id) && m_answers.contains(id) && !m_summarising.contains(id)) {
        m_steered.insert(id);
        stop(id);
    }
    return true;
}

QString Ai::commandText(const QString& id, const QString& command) {
    const QList<core::AiCommand> all = commands();
    const auto found = std::ranges::find(all, command, &core::AiCommand::id);
    if (found == all.end()) {
        return {};
    }
    core::SnippetContext context{
        .now = QDateTime::currentDateTime(),
        .clipboard = {QGuiApplication::clipboard()->text().left(kMostToWorkOn)},
        .selection = textToWorkOn(),
        .arguments = {}};
    const QList<core::SnippetArgument> wanted = core::snippetArguments(found->prompt);
    for (const core::SnippetArgument& argument : wanted) {
        const QString value = core::chooseArgument({}, argument);
        // What has no default is for the user to fill in.
        context.arguments.insert(argument.name,
                                 value.isEmpty() ? u'[' + argument.name + u']' : value);
    }
    if (const auto chat = m_chats.find(id); chat != m_chats.end()) {
        chat->outside = true; // The selected text may come from anywhere.
    }
    return core::expandSnippet(found->prompt, context);
}

void Ai::writeInWindow(const QString& text) {
    openWindow({}, {}, {});
    if (!m_window.isNull() && !text.isEmpty()) {
        QMetaObject::invokeMethod(m_window.data(), "write", Q_ARG(QString, text));
    }
}

void Ai::setDictating(bool dictating) {
    if (dictating != m_dictating) {
        m_dictating = dictating;
        emit dictatingChanged();
    }
}

} // namespace daylayer::app
