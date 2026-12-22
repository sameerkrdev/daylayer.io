// SPDX-License-Identifier: GPL-3.0-or-later
// Memory from chats (AI-095) and from a project's chats (AI-168): a model that the user chose finds
// lasting facts in what they wrote. By itself this runs at most once a day, and only with a model
// on this computer; with any other the user presses "Learn now" each time.
#include "ai/ai.h"
#include "core/ai/memory.h"
#include "launcher/launch.h"

#include <QDateTime>

#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

core::AiMemory Ai::memoryOf(const QString& project) const {
    return project.isEmpty() ? m_library.memory() : m_tools.projectMemory(project);
}

void Ai::keepMemory(const QString& project, const core::AiMemory& memory) {
    if (project.isEmpty()) {
        m_library.setMemory(memory);
    } else {
        m_tools.setProjectMemory(project, memory);
    }
    change();
}

void Ai::setFacts(const QString& project, const QString& facts) {
    core::AiMemory memory = memoryOf(project);
    if (facts != memory.facts.join(u'\n')) {
        memory.facts = facts.split(u'\n', Qt::SkipEmptyParts);
        keepMemory(project, memory);
    }
}

void Ai::setLearner(const QString& project, const QString& model) {
    core::AiMemory memory = memoryOf(project);
    if (model == memory.model) {
        return;
    }
    if (memory.model.isEmpty()) {
        memory.read = QDateTime::currentDateTime(); // Not what was written before it was on.
    }
    memory.model = model;
    keepMemory(project, memory);
    if (model.isEmpty() && m_learnsFor == project) {
        delete m_learning;
        emit learningChanged();
    }
}

void Ai::learnNow(const QString& project) {
    learn(project, true);
}

void Ai::learn(const QString& project, bool asked) {
    const core::AiMemory memory = memoryOf(project);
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
        if (!m_passing.contains(chat.id) && (project.isEmpty() || chat.project == project)) {
            chats.append(chat);
        }
    }
    const QString request = core::memoryRequest(
        chats, memory.facts, asked ? QDateTime() : memory.read, m_tools.projectName(project));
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
    m_learnsFor = project;
    emit learningChanged();
    connect(running, &AiAnswer::finished, this,
            [this, running, project, now, asked](const QString& problem) {
                running->deleteLater();
                m_learning.clear();
                learnt(project, *running, problem, now, asked);
                emit learningChanged();
            });
}

void Ai::learnt(const QString& project, const AiAnswer& answer, const QString& problem,
                const QDateTime& began, bool asked) {
    if (!problem.isEmpty()) {
        if (asked) {
            emit message(problem);
        }
        return;
    }
    core::AiMemory memory = memoryOf(project);
    const QStringList facts = core::factsIn(answer.text());
    memory.read = began;
    // An answer without facts does not take away those that there are.
    const bool isNew = !facts.isEmpty() && facts != memory.facts;
    if (isNew) {
        memory.facts = facts;
    }
    keepMemory(project, memory);
    if (asked) {
        emit message(isNew ? tr("The memory is updated. Look it over below.")
                           : tr("Nothing new was found."));
    } else if (isNew) {
        launch::notify(tr("AI memory updated"),
                       project.isEmpty()
                           ? tr("Settings, AI answers shows what it noted about you.")
                           : tr("Settings, AI answers, Projects shows what it noted."));
    }
}

} // namespace daylayer::app
