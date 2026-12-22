// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ai/answer.h"
#include "ai/tools/built_in_tools.h"
#include "core/ai/tools/tool.h"

#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

namespace daylayer::app {

class AiTools;

// The chat that an answer with tools is for.
struct ToolChat {
    QString chat;  // Its id.
    QString title; // For the log.
    QString text;  // The user's message; "@files" in it chooses tools (AI-117).
    bool outside = false;
    bool automated = false; // Nobody looks at it (ADR 0027).
    QStringList allowed;    // Then: tools that may do more than read.
    QStringList off{};      // Groups that the user took from this chat (AI-192).
    bool sees = false;      // Its model can look at pictures.
};

// Runs the tools that one answer asks for, one after the other, and gives the model what they
// said (ADR 0026). A child of its answer.
class ToolRun : public QObject {
    Q_OBJECT

public:
    ToolRun(AiTools& tools, AiAnswer& answer, ToolChat chat);

    // What was done so far, a line each, to show.
    [[nodiscard]] const QStringList& steps() const { return m_steps; }
    // Whether the chat now holds text that is not the user's.
    [[nodiscard]] bool outside() const { return m_chat.outside; }

signals:
    void stepped();

private:
    void next();
    void make(const core::AiToolCall& call);
    // Shows the user a question of the model's (AI-193).
    void ask(const core::AiToolCall& call, const core::AiTool& tool, const PreparedCall& prepared);
    void run(const core::AiToolCall& call, const core::AiTool& tool, const PreparedCall& prepared,
             bool asked);
    void finish(const core::AiToolCall& call, const core::AiTool& tool, const QString& text);
    void step(const QString& text);

    AiTools& m_tools;
    AiAnswer& m_answer;
    ToolChat m_chat;
    core::ToolBudget m_budget;
    QList<core::AiTool> m_offered;
    QList<core::AiToolCall> m_calls; // Still to make.
    QList<core::AiMessage> m_results;
    QList<core::AiMessage> m_pictures; // What tools saw; after the results, as a user's message.
    QSet<QString> m_refused;
    QStringList m_steps;
    bool m_over = false; // The answer ended, or was stopped.
};

} // namespace daylayer::app
