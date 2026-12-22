// SPDX-License-Identifier: GPL-3.0-or-later
// Memory from chats (AI-095): a model that the user chose finds lasting facts in what they wrote.
// By itself this runs at most once a day, and only with a model on this computer; with any other
// the user presses "Learn now" each time.
#include "ai/ai.h"
#include "core/ai/memory.h"
#include "launcher/launch.h"

#include <QDateTime>

namespace daylayer::app {

using namespace Qt::StringLiterals;

void Ai::setMemory(const QString& facts) {
    if (facts != memory()) {
        core::AiMemory memory = m_library.memory();
        memory.facts = facts.split(u'\n', Qt::SkipEmptyParts);
        m_library.setMemory(memory);
        change();
    }
}

void Ai::setMemoryModel(const QString& model) {
    core::AiMemory memory = m_library.memory();
    if (model == memory.model) {
        return;
    }
    if (memory.model.isEmpty()) {
        memory.read = QDateTime::currentDateTime(); // Not what was written before it was on.
    }
    memory.model = model;
    m_library.setMemory(memory);
    if (model.isEmpty()) {
        delete m_learning;
        emit learningChanged();
    }
    change();
}

void Ai::learnNow() {
    learn(true);
}

void Ai::learn(bool asked) {
    const core::AiMemory memory = m_library.memory();
    if (memory.model.isEmpty() || !m_learning.isNull()) {
        return;
    }
    const auto choice = choose(memory.model);
    if (!choice) {
        if (asked) {
            emit message(tr("Its model is gone. Choose another."));
        }
        return;
    }
    const QDateTime now = QDateTime::currentDateTime();
    if (!asked && (!isLocal(*choice) || memory.read.addDays(1) > now || !m_answers.isEmpty())) {
        return;
    }
    loadChats();
    QList<core::Chat> chats;
    for (const core::Chat& chat : std::as_const(m_chats)) {
        if (!m_passing.contains(chat.id)) {
            chats.append(chat);
        }
    }
    const QString request =
        core::memoryRequest(chats, memory.facts, asked ? QDateTime() : memory.read);
    if (request.isEmpty()) {
        if (asked) {
            emit message(tr("There are no chats to learn from yet."));
        }
        return;
    }
    auto* running = new AiAnswer(m_network, choice->provider, choice->model,
                                 {{.role = u"user"_s, .text = request}}, this,
                                 {.effort = {}, .creativity = {}, .model = infoOf(*choice)});
    m_learning = running;
    emit learningChanged();
    connect(running, &AiAnswer::finished, this,
            [this, running, now, asked](const QString& problem) {
                running->deleteLater();
                m_learning.clear();
                learnt(*running, problem, now, asked);
                change();
                emit learningChanged();
            });
}

void Ai::learnt(const AiAnswer& answer, const QString& problem, const QDateTime& began,
                bool asked) {
    if (!problem.isEmpty()) {
        if (asked) {
            emit message(problem);
        }
        return;
    }
    core::AiMemory memory = m_library.memory();
    const QStringList facts = core::factsIn(answer.text());
    memory.read = began;
    // An answer without facts does not take away those that there are.
    const bool isNew = !facts.isEmpty() && facts != memory.facts;
    if (isNew) {
        memory.facts = facts;
    }
    m_library.setMemory(memory);
    if (asked) {
        emit message(isNew ? tr("The memory is updated. Look it over below.")
                           : tr("Nothing new was found."));
    } else if (isNew) {
        launch::notify(tr("AI memory updated"),
                       tr("Settings, AI answers shows what it noted about you."));
    }
}

} // namespace daylayer::app
