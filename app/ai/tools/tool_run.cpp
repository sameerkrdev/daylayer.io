// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/tools/tool_run.h"

#include "ai/tools/ai_tools.h"

#include <QPointer>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using core::AiTool;
using core::AiToolCall;

ToolRun::ToolRun(AiTools& tools, AiAnswer& answer, ToolChat chat)
    : QObject(&answer), m_tools(tools), m_answer(answer), m_chat(std::move(chat)) {
    answer.waitForTools();
    connect(&answer, &AiAnswer::finished, this, [this] {
        m_over = true;
        m_calls.clear();
        m_tools.forget(this);
    });
    connect(&answer, &AiAnswer::toolsWanted, this, [this](const QList<AiToolCall>& calls) {
        m_calls = calls;
        m_results.clear();
        next();
    });
    m_tools.offer(m_chat, this, [this](const QList<AiTool>& offered) {
        if (!m_over) {
            m_offered = offered;
            m_answer.useTools(core::toolList(offered));
        }
    });
}

void ToolRun::step(const QString& text) {
    constexpr qsizetype kMaxStep = 300;
    m_steps.append(core::visibleText(text.simplified().left(kMaxStep)));
    emit stepped();
}

// NOLINTNEXTLINE(misc-no-recursion): once per call, and there is a budget.
void ToolRun::next() {
    if (m_over) {
        return;
    }
    if (m_calls.isEmpty()) {
        m_answer.goOn(std::exchange(m_results, {}), m_budget.takeRound());
        return;
    }
    make(m_calls.takeFirst());
}

// NOLINTNEXTLINE(misc-no-recursion): once per call, and there is a budget.
void ToolRun::finish(const AiToolCall& call, const AiTool& tool, const QString& text) {
    if (m_over) {
        return;
    }
    m_results.append({.role = u"tool"_s,
                      .text = core::toolResult(tool, text),
                      .calls = {},
                      .callId = call.id,
                      .tool = call.name});
    next();
}

// NOLINTNEXTLINE(misc-no-recursion): once per call, and there is a budget.
void ToolRun::make(const AiToolCall& call) {
    const auto found = std::ranges::find(m_offered, call.name, &AiTool::name);
    const AiTool tool = found == m_offered.end() ? AiTool{.name = call.name,
                                                          .group = {},
                                                          .title = {},
                                                          .description = {},
                                                          .parameters = {},
                                                          .outside = false}
                                                 : *found;
    // NOLINTNEXTLINE(misc-no-recursion): once per call, and there is a budget.
    const auto refuse = [this, &call, &tool](const QString& why) {
        AiTool plain = tool;
        plain.outside = false; // Daylayer's own words.
        finish(call, plain, why);
    };
    if (found == m_offered.end()) {
        refuse(u"There is no such tool."_s);
        return;
    }
    if (!m_budget.takeCall()) {
        refuse(u"No more tools for this answer. Answer with what you have."_s);
        return;
    }
    if (m_refused.contains(tool.name)) {
        refuse(u"The user refused this tool. Go on without it."_s);
        return;
    }
    const PreparedCall prepared =
        call.broken ? PreparedCall{.problem = u"The arguments are not a JSON object."_s,
                                   .effect = {},
                                   .run = {}}
                    : m_tools.prepare(tool, call.arguments);
    if (!prepared.problem.isEmpty()) {
        step(tr("%1: not done").arg(tool.title));
        m_tools.log(m_chat.title, tool, call.arguments, prepared.problem);
        refuse(prepared.problem);
        return;
    }
    // Asked for now, not when it was offered: the user may have turned it off meanwhile.
    switch (m_tools.verdict(tool, m_chat.outside)) {
    case core::Verdict::Run:
        run(call, tool, prepared, false);
        return;
    case core::Verdict::Refuse:
        m_tools.log(m_chat.title, tool, call.arguments, tr("Off"));
        refuse(u"The user turned this tool off."_s);
        return;
    case core::Verdict::Ask:
        break;
    }
    m_tools.askUser({.chat = m_chat.chat,
                     .automated = m_chat.automated,
                     .tool = tool,
                     .effect = prepared.effect,
                     .arguments = call.arguments,
                     .canAlways = core::canAlways(tool) && !m_chat.outside,
                     .context = this,
                     .done = [this, call, tool, prepared](bool allowed) {
                         if (m_over) {
                             return;
                         }
                         if (allowed) {
                             run(call, tool, prepared, true);
                             return;
                         }
                         m_refused.insert(tool.name);
                         step(tr("%1: you refused").arg(tool.title));
                         m_tools.log(m_chat.title, tool, call.arguments, tr("Refused"));
                         AiTool plain = tool;
                         plain.outside = false;
                         finish(call, plain,
                                u"The user refused this. Do not try it again; go on without it."_s);
                     }});
}

void ToolRun::run(const AiToolCall& call, const AiTool& tool, const PreparedCall& prepared,
                  bool asked) {
    step(prepared.effect.isEmpty() ? tool.title : tool.title + u": "_s + prepared.effect);
    m_chat.outside = m_chat.outside || tool.outside;
    prepared.run([self = QPointer(this), call, tool, asked](const QString& text, bool ok) {
        if (self.isNull()) {
            return;
        }
        QString outcome = asked ? tr("Allowed by you") : tr("Ran");
        outcome += ok ? tr(", %1 characters came back").arg(text.size()) : tr(", but it failed");
        self->m_tools.log(self->m_chat.title, tool, call.arguments, outcome);
        self->finish(call, tool, text);
    });
}

} // namespace daylayer::app
