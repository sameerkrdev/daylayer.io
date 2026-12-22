// SPDX-License-Identifier: GPL-3.0-or-later
// AI answers in the palette: questions, and AI commands (AI-047, AI-050). Every row that sends
// something says where it goes.
#include "core/palette/snippet.h"
#include "launch.h"
#include "launcher.h"
#include "palette.h"
#include "palette_model.h"
#include "sources.h"

#include <QClipboard>
#include <QGuiApplication>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;

constexpr qsizetype kMaxText = 100'000;
constexpr qsizetype kShown = 120;

// Whether the prompt has this placeholder, with or without modifiers.
bool uses(const core::AiCommand& command, const QString& placeholder) {
    return command.prompt.contains(u'{' + placeholder);
}

// Selected text, or else copied text.
QString textToWorkOn() {
    const QClipboard* clipboard = QGuiApplication::clipboard();
    QString text;
    if (clipboard->supportsSelection()) {
        text = clipboard->text(QClipboard::Selection);
    }
    return (text.trimmed().isEmpty() ? clipboard->text() : text).left(kMaxText);
}

} // namespace

void Launcher::loadAi() {
    QList<PaletteItem> items;
    if (m_ai.available()) {
        const auto window = [this](const QString& id, const QString& title,
                                   const QString& keywords) {
            PaletteItem entry = item(id, title, u"icon:callout"_s,
                                     {{.title = tr("Open"), .icon = u"play"_s, .run = [this, id] {
                                           (void)openChat(id, {});
                                           return QString();
                                       }}});
            entry.keywords = {keywords};
            entry.kind = tr("Command");
            return entry;
        };
        items << window(u"ai.chat"_s, tr("AI chat"), u"conversation history gpt claude ollama"_s);
        for (const core::AiPreset& preset : m_ai.allPresets()) {
            items << window(u"ai.preset."_s + preset.id, tr("New chat: %1").arg(preset.name),
                            u"ai preset"_s);
        }
        const QList<core::AiCommand> commands = m_ai.commands();
        for (const core::AiCommand& command : commands) {
            PaletteItem entry = item(u"page.ai."_s + command.id, command.name, u"icon:emoji"_s,
                                     {{.title = tr("Open"),
                                       .icon = u"play"_s,
                                       .run =
                                           [this, command] {
                                               openAiCommand(command, {});
                                               return QString();
                                           },
                                       .after = After::Stay}});
            entry.keywords = {u"ai text selection"_s};
            entry.kind = tr("AI command");
            items << entry;
        }
    }
    m_model.setGroup(tr("AI"), items, PaletteModel::Home::SearchOnly);
}

bool Launcher::openOwnWindow(const QString& id, const QString& activationToken) {
    if (id == u"page.emoji" || id == u"page.clipboard" || id == u"page.snippets") {
        openPicker(id.sliced(5), activationToken); // From when it was a page of the palette.
        return true;
    }
    return openChat(id, activationToken);
}

bool Launcher::openChat(const QString& id, const QString& activationToken) {
    const QString preset = u"ai.preset."_s;
    if ((id != u"ai.chat" && !id.startsWith(preset)) || !m_ai.available()) {
        return false;
    }
    m_palette.hide();
    m_ai.openWindow({}, id.startsWith(preset) ? id.sliced(preset.size()) : QString(),
                    activationToken);
    return true;
}

QList<PaletteItem> Launcher::askRows(const QString& query) {
    const QString question = query.trimmed();
    const QString name = m_ai.nameOf({});
    if (name.isEmpty() || question.isEmpty()) {
        return {};
    }
    PaletteItem row =
        item({}, tr("Ask %1: “%2”").arg(name, question), u"icon:emoji"_s,
             {{.title = tr("Ask"),
               .icon = u"play"_s,
               .run =
                   [this, question] {
                       m_palette.showAnswer(m_ai.ask({}, question, {}, false), u"show"_s);
                       return QString();
                   },
               .after = After::Stay}});
    row.subtitle = m_ai.whereOf(QString());
    return {row};
}

PaletteItem Launcher::aiCommandRow(const core::AiCommand& command, const QString& title,
                                   const QString& text, const QHash<QString, QString>& arguments) {
    PaletteItem row =
        item({}, title, u"icon:emoji"_s,
             {{.title = tr("Ask"),
               .icon = u"play"_s,
               .run =
                   [this, command, text, arguments] {
                       const core::SnippetContext context{
                           .now = QDateTime::currentDateTime(),
                           .clipboard = {QGuiApplication::clipboard()->text().left(kMaxText)},
                           .selection = text,
                           .arguments = arguments};
                       m_palette.showAnswer(m_ai.ask(command.name,
                                                     core::expandSnippet(command.prompt, context),
                                                     command.model, true),
                                            command.output);
                       return QString();
                   },
               .after = After::Stay}});
    row.subtitle = m_ai.whereOf(command.model);
    row.text = text;
    return row;
}

QList<PaletteItem> Launcher::askAboutRows(const QString& text) {
    QList<PaletteItem> result;
    if (!m_ai.available()) {
        return result;
    }
    const QList<core::AiCommand> commands = m_ai.commands();
    for (const core::AiCommand& command : commands) {
        // Those that ask for something first have their own page.
        if (uses(command, u"selection"_s) && core::snippetArguments(command.prompt).isEmpty() &&
            !m_ai.whereOf(command.model).isEmpty()) {
            result.append(aiCommandRow(command, command.name, text, {}));
        }
    }
    return result;
}

void Launcher::openAiCommand(const core::AiCommand& command,
                             const QHash<QString, QString>& arguments) {
    const QList<core::SnippetArgument> wanted = core::snippetArguments(command.prompt);
    for (const core::SnippetArgument& argument : wanted) {
        if (arguments.contains(argument.name)) {
            continue;
        }
        QList<std::pair<QString, QString>> suggestions;
        for (const QString& option : argument.options) {
            suggestions.append({tr("Choose"), option});
        }
        if (argument.options.isEmpty() && !argument.fallback.isEmpty()) {
            suggestions.append({tr("As usual"), argument.fallback});
        }
        ask(
            command.name, tr("What goes into “%1”").arg(argument.name),
            [this, command, arguments, argument](const QString& typed) {
                QHash<QString, QString> filled = arguments;
                filled.insert(argument.name, core::chooseArgument(typed, argument));
                openAiCommand(command, filled);
                return QString();
            },
            suggestions);
        return;
    }
    // Asked for its items again when the selection changes: it reaches the palette a moment after
    // that opens.
    m_aiPage = command.name;
    m_model.pushPage(
        {.title = command.name,
         .placeholder = tr("Enter sends it"),
         .items =
             [this, command, arguments](const QString&) {
                 const bool wantsText = uses(command, u"selection"_s);
                 const bool wantsClip = uses(command, u"clipboard"_s);
                 const QString text = wantsText ? textToWorkOn() : QString();
                 const QString copied =
                     wantsClip ? QGuiApplication::clipboard()->text() : QString();
                 const QString shown = (wantsText ? text : copied).left(kShown).simplified();
                 const auto info = [](const QString& what) {
                     return QList<PaletteItem>{item({}, what, u"icon:info"_s, {})};
                 };
                 if ((wantsText || wantsClip) && shown.isEmpty()) {
                     return info(tr("Select or copy some text in any app first."));
                 }
                 if (m_ai.whereOf(command.model).isEmpty()) {
                     return info(tr("Its model is gone. Choose another in Settings, AI answers."));
                 }
                 return QList<PaletteItem>{
                     aiCommandRow(command, shown.isEmpty() ? command.name : u"“"_s + shown + u"”"_s,
                                  text, arguments)};
             },
         .filtered = false});
}

// Into the app that the user came from, where the companion can (ADR 0017). It is copied as well:
// an app that does not take it would lose an answer that cannot be asked for again.
void Launcher::typeAnswer(const QString& text) {
    const QString clean = text.trimmed(); // A last line break would send it in some apps.
    launch::copy(clean);
    m_palette.hide();
    if (Companion::isRunning()) {
        m_typingAnswer = true;
        m_companion.type(clean);
    }
}

} // namespace daylayer::app
