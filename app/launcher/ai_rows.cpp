// SPDX-License-Identifier: GPL-3.0-or-later
// AI answers in the palette: questions, and AI commands (AI-047, AI-050). Every row that sends
// something says where it goes.
#include "ai/ai_parts.h"
#include "core/palette/snippet.h"
#include "launch.h"
#include "launcher.h"
#include "palette.h"
#include "palette_model.h"
#include "preferences.h"
#include "sources.h"

#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QLocale>
#include <QScreen>
#include <QTimer>

#include <algorithm>
#include <chrono>
#include <functional>
#include <tuple>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;

constexpr qsizetype kMaxText = 100'000;
constexpr qsizetype kShown = 120;
constexpr qsizetype kMostOffers = 30;
// shortcut: Wayland hands over the selection a moment after the palette has the keyboard, and does
// not say when nothing is selected; watch QClipboard::selectionChanged if this is too short.
constexpr std::chrono::milliseconds kSelectionDelay{250};

// Whether the prompt has this placeholder, with or without modifiers.
bool uses(const core::AiCommand& command, const QString& placeholder) {
    return command.prompt.contains(u'{' + placeholder);
}

bool hasWords(const QString& query, const QString& text) {
    const QStringList words = query.split(u' ', Qt::SkipEmptyParts);
    return std::ranges::all_of(
        words, [&text](const QString& word) { return text.contains(word, Qt::CaseInsensitive); });
}

} // namespace

PaletteItem Launcher::aiCommandRow(const core::AiCommand& command) {
    PaletteItem entry = item(u"page.ai."_s + command.id, command.name,
                             u"icon:"_s + (command.icon.isEmpty() ? u"emoji"_s : command.icon),
                             {{.title = tr("Open"),
                               .icon = u"play"_s,
                               .run =
                                   [this, command] {
                                       openAiCommand(command, {});
                                       return QString();
                                   },
                               .after = After::Stay}});
    entry.keywords = {u"ai text selection "_s + command.tags};
    entry.kind = tr("AI command");
    const QList<core::SnippetArgument> wanted = core::snippetArguments(command.prompt);
    for (const core::SnippetArgument& argument : wanted) {
        PaletteField field{.name = argument.name,
                           .optional = !argument.fallback.isEmpty() || !argument.options.isEmpty()};
        for (const QString& option : argument.options) {
            field.choices.append({option, option});
        }
        entry.fields.append(field);
    }
    entry.fieldsStay = true;
    if (!wanted.isEmpty()) {
        entry.runFields = [this, command, wanted](const QStringList& values) {
            QHash<QString, QString> filled;
            for (qsizetype i = 0; i < wanted.size(); ++i) {
                filled.insert(wanted.at(i).name,
                              core::chooseArgument(values.value(i), wanted.at(i)));
            }
            openAiCommand(command, filled);
            return QString();
        };
    }
    return entry;
}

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
            return entry;
        };
        items << window(u"ai.chat"_s, tr("AI chat"), u"conversation history gpt claude ollama"_s);
        const QList<core::AiPreset> presets = m_ai.allPresets();
        for (const core::AiPreset& preset : presets) {
            items << window(u"ai.preset."_s + preset.id, tr("New chat: %1").arg(preset.name),
                            u"ai ask preset "_s + preset.tags);
            if (!preset.icon.isEmpty()) {
                items.last().icon = u"icon:"_s + preset.icon;
            }
        }
        const QVariantList projects = m_ai.tools()->projectRows();
        for (const QVariant& project : projects) {
            const QVariantMap row = project.toMap();
            items << window(u"ai.project."_s + row.value(u"id"_s).toString(),
                            tr("New chat in %1").arg(row.value(u"name"_s).toString()),
                            u"ai project"_s);
            items.last().icon = u"icon:folder"_s;
        }
        const auto direct = [](const QString& id, const QString& title, const QString& icon,
                               const QString& keywords, const std::function<void()>& run) {
            PaletteItem entry = item(id, title, u"icon:"_s + icon,
                                     {{.title = tr("Ask"),
                                       .icon = u"play"_s,
                                       .run =
                                           [run] {
                                               run();
                                               return QString();
                                           },
                                       .after = After::Stay}});
            entry.keywords = {keywords};
            entry.kind = tr("AI command");
            return entry;
        };
        items << direct(u"page.ai.quick-fix"_s, tr("Quick Fix the selected text"), u"check"_s,
                        u"ai spelling grammar correct typo"_s, [this] { quickFix(); });
        for (const auto& [what, title, icon] :
             {std::tuple{u"selection"_s, tr("Ask AI about the selected text"), u"text"_s},
              std::tuple{u"area"_s, tr("Ask AI about an area of the screen"), u"select"_s},
              std::tuple{u"window"_s, tr("Ask AI about the window in front"), u"monitor"_s},
              std::tuple{u"screen"_s, tr("Ask AI about the whole screen"), u"fullscreen"_s},
              std::tuple{u"file"_s, tr("Ask AI about a file"), u"folder"_s}}) {
            items << direct(u"page.ai.about."_s + what, title, icon,
                            u"ai attach picture screenshot see"_s,
                            [this, what] { askAbout(what); });
        }
        const QList<core::AiCommand> commands = m_ai.commands();
        for (const core::AiCommand& command : commands) {
            items << aiCommandRow(command);
        }
        items << askServerRows();
    }
    if (items.isEmpty() && preferences::extensionOn(u"ai"_s)) {
        PaletteItem setup = item(u"ai.chat"_s, tr("Set up AI answers"), u"icon:callout"_s,
                                 {{.title = tr("Open"), .icon = u"sliders"_s, .run = [this] {
                                       (void)openChat(u"ai.chat"_s, {});
                                       return QString();
                                   }}});
        setup.keywords = {u"chat gpt claude ollama ask"_s};
        items << setup;
    }
    m_model.setGroup(tr("AI"), items, PaletteModel::Home::SearchOnly);
}

// "Ask GitHub": a question for the tools of one MCP server, in the chat window (AI-198).
QList<PaletteItem> Launcher::askServerRows() {
    QList<PaletteItem> result;
    if (!m_ai.tools()->on()) {
        return result;
    }
    for (const core::McpServer& server : m_ai.tools()->settings().servers()) {
        if (!server.on) {
            continue;
        }
        const QString title = tr("Ask %1").arg(core::visibleText(server.name));
        const auto send = [this, group = core::shortName(server.name)](const QString& question) {
            if (question.trimmed().isEmpty()) {
                return tr("Write a question.");
            }
            m_palette.hide();
            m_ai.askInWindow(u'@' + group + u' ' + question.trimmed());
            return QString();
        };
        PaletteItem entry = item(u"page.ai.server."_s + server.id, title, u"icon:layers"_s,
                                 {{.title = tr("Ask"),
                                   .icon = u"play"_s,
                                   .run =
                                       [this, title, send] {
                                           ask(title, tr("Your question"), send);
                                           return QString();
                                       },
                                   .after = After::Stay}});
        entry.keywords = {u"ai mcp server tools "_s};
        entry.kind = tr("AI command");
        entry.fields = {{.name = tr("Question")}};
        entry.runFields = [send](const QStringList& values) { return send(values.value(0)); };
        result << entry;
    }
    return result;
}

bool Launcher::openOwnWindow(const QString& id, const QString& activationToken) {
    if (id == u"page.emoji" || id == u"page.clipboard" || id == u"page.snippets") {
        openPicker(id.sliced(5), activationToken);
        return true;
    }
    if (id == u"look.open" && preferences::extensionOn(u"look"_s)) {
        m_palette.hide();
        m_look.open(activationToken);
        return true;
    }
    if (id == u"page.monitor" && preferences::extensionOn(u"monitor"_s)) {
        m_palette.hide();
        m_monitor.open({}, activationToken);
        return true;
    }
    return openChat(id, activationToken);
}

bool Launcher::openChat(const QString& id, const QString& activationToken) {
    const QString preset = u"ai.preset."_s;
    const QString project = u"ai.project."_s;
    if (id != u"ai.chat" && !id.startsWith(preset) && !id.startsWith(project)) {
        return false;
    }
    m_palette.hide();
    if (!m_ai.available()) {
        emit settingsWanted(u"ai"_s);
        return true;
    }
    if (id.startsWith(project)) {
        const QString chat = m_ai.newChat({});
        m_ai.setChatProject(chat, id.sliced(project.size()));
        m_ai.openWindow(chat, {}, activationToken);
        return true;
    }
    m_ai.openWindow({}, id.startsWith(preset) ? id.sliced(preset.size()) : QString(),
                    activationToken);
    return true;
}

// "@" and a tool, server or skill, then the question. Without tools it is a plain question.
QList<PaletteItem> Launcher::mentionRows(const QString& typed) {
    const QVariantList names = m_ai.tools()->mentions(typed);
    if (names.isEmpty()) {
        const QList<PaletteItem> rows =
            askRows(m_ai.tools()->isMentioned(u'@' + typed) ? u'@' + typed : typed);
        return rows.isEmpty() ? QList<PaletteItem>{item({}, tr("Type a question for the AI"),
                                                        u"icon:info"_s, {})}
                              : rows;
    }
    QList<PaletteItem> rows;
    for (const QVariant& name : names) {
        const QString mention = u'@' + name.toString();
        rows << item({}, mention, u"icon:grid"_s,
                     {{.title = tr("Use it"),
                       .icon = u"check"_s,
                       .run =
                           [this, mention] {
                               m_palette.search(mention + u' ');
                               return QString();
                           },
                       .after = After::Stay}});
    }
    return rows;
}

QList<PaletteItem> Launcher::askRows(const QString& query) {
    const QString question = query.trimmed();
    const QString name = m_ai.nameOf(m_ai.quickModel());
    if (question.isEmpty()) {
        return {};
    }
    if (name.isEmpty()) {
        PaletteItem row = item({}, tr("Set up AI answers"), u"icon:emoji"_s,
                               {{.title = tr("Open"), .icon = u"sliders"_s, .run = [this] {
                                     emit settingsWanted(u"ai"_s);
                                     return QString();
                                 }}});
        row.subtitle = tr("Free on this computer, or with an account of yours");
        return {row};
    }
    PaletteItem row = item(
        {}, tr("Ask %1: “%2”").arg(name, question), u"icon:emoji"_s,
        {{.title = tr("Ask"),
          .icon = u"play"_s,
          .run =
              [this, question] {
                  if (m_ai.tools()->isMentioned(question)) {
                      // Tools ask in the chat window.
                      m_palette.hide();
                      m_ai.askInWindow(question);
                      return QString();
                  }
                  m_palette.showAnswer(m_ai.ask({}, question, m_ai.quickModel(), false), u"show"_s);
                  return QString();
              },
          .after = After::Stay}});
    row.subtitle = m_ai.whereOf(m_ai.quickModel());
    return {row};
}

void Launcher::startAiCommand(const core::AiCommand& command, const QString& text,
                              const QHash<QString, QString>& arguments) {
    const core::SnippetContext context{
        .now = QDateTime::currentDateTime(),
        .clipboard = {QGuiApplication::clipboard()->text().left(kMaxText)},
        .selection = text,
        .arguments = arguments};
    const QString chat = m_ai.ask(command.name, core::expandSnippet(command.prompt, context),
                                  m_ai.commandModel(command), true,
                                  {.effort = command.effort, .creativity = command.creativity});
    if (command.id == u"fix") {
        m_ai.setOriginal(chat, text);
    }
    m_palette.showAnswer(chat, command.output);
}

// One key: no page in between, as the user asked for just this. Only selected text, never what
// was copied some time ago.
void Launcher::quickFix() {
    m_palette.setStatus(tr("Reading the selected text..."));
    QTimer::singleShot(kSelectionDelay, this, [this] {
        const QClipboard* clipboard = QGuiApplication::clipboard();
        const QString text = clipboard->supportsSelection()
                                 ? clipboard->text(QClipboard::Selection).left(kMaxText)
                                 : QString();
        const QList<core::AiCommand> commands = m_ai.commands();
        const auto fix = std::ranges::find(commands, u"fix"_s, &core::AiCommand::id);
        if (!m_palette.isVisible() || fix == commands.end()) {
            return;
        }
        if (text.trimmed().isEmpty()) {
            m_palette.setStatus(tr("Select some text in any app first."));
            return;
        }
        m_palette.setStatus({});
        startAiCommand(*fix, text, {});
    });
}

void Launcher::askAbout(const QString& what) {
    if (m_ai.whereOf(m_ai.quickModel()).isEmpty()) {
        m_palette.setStatus(tr("Its model is gone. Choose another in Settings, AI answers."));
        return;
    }
    const QString chat = m_ai.openQuick();
    m_palette.showAnswer(chat, u"show"_s);
    if (what == u"file") {
        m_ai.attachFile(chat);
    } else if (what == u"selection") {
        QTimer::singleShot(kSelectionDelay, this,
                           [this, chat] { (void)m_ai.attachSelection(chat); });
    } else {
        m_ai.attachScreen(chat, what);
    }
}

void Launcher::setUpAttachments() {
    m_ai.setOffers(
        [this](const QString& kind, const QString& query) { return aiOffers(kind, query); });
    connect(m_ai.tools(), &AiTools::changed, this, &Launcher::loadAi); // Its projects.
    connect(&m_ai, &Ai::dictationWanted, this, &Launcher::dictateToChat);
    connect(&m_dictation, &Dictation::changed, this,
            [this] { m_ai.setDictating(m_dictation.state() != Dictation::State::Idle); });
    connect(&m_ai, &Ai::screenWanted, this, &Launcher::lookAtScreen);
    connect(&m_ai, &Ai::quickWanted, this, [this](const QString& chat) {
        m_palette.show({});
        m_palette.showAnswer(chat, u"show"_s);
    });
    connect(&m_ai, &Ai::aboveWanted, this, [this](bool above) {
        m_companion.keepChatAbove(above, [this] {
            emit m_ai.message(
                tr("Log out and in once, so that the chat can stay over other windows."));
        });
    });
}

void Launcher::dictateToChat(const QString& chat) {
    if (m_dictation.state() == Dictation::State::Idle &&
        (!preferences::extensionOn(u"dictation"_s) || !Dictation::missing().isEmpty())) {
        emit m_ai.message(tr("Turn on and set up Dictation in the settings first."));
        return;
    }
    dictate({}, [this, chat](const QString& text) {
        const bool window = m_ai.isInWindow(chat);
        if (window || m_palette.isVisible()) {
            emit m_ai.dictated(chat, text, window);
        } else {
            showDictated(text); // Closed meanwhile.
        }
    });
}

QList<Ai::Offer> Launcher::noteOffers(const QString& query) {
    const QDateTime now = QDateTime::currentDateTime();
    QList<Ai::Offer> result;
    const QList<Notes::Found> notes = m_notes.search(query).mid(0, kMostOffers);
    for (const Notes::Found& found : notes) {
        result.append({.title = found.note.title,
                       .details = agoText(found.note.modified, now),
                       .make = [note = found.note] {
                           return core::AiAttachment{
                               .kind = u"note"_s, .title = note.title, .text = note.text};
                       }});
    }
    return result;
}

QList<Ai::Offer> Launcher::clipOffers(const QString& query) {
    const QDateTime now = QDateTime::currentDateTime();
    QList<Ai::Offer> result;
    const QList<Clip> clips = m_history.clips();
    for (const Clip& clip : clips) {
        const bool picture = !clip.image.isEmpty();
        QString title = clip.title;
        if (title.isEmpty()) {
            title = picture ? tr("Copied picture") : clip.text.left(kShown).simplified();
        }
        if (result.size() == kMostOffers || !hasWords(query, title + u' ' + clip.text)) {
            continue;
        }
        result.append({.title = title,
                       .details = sizeText(clip) + u"  ·  "_s + agoText(clip.copied, now),
                       .make = [clip, title, picture] {
                           core::AiAttachment made{
                               .kind = u"clip"_s, .title = title, .text = clip.text};
                           if (QFile file(clip.image); picture && file.open(QIODevice::ReadOnly)) {
                               made.picture = file.readAll();
                           }
                           return made;
                       }});
    }
    return result;
}

QList<Ai::Offer> Launcher::eventOffers(const QString& query) {
    const QDateTime now = QDateTime::currentDateTime();
    QList<Ai::Offer> result;
    const QList<core::CalendarEvent> events = m_calendar.events();
    for (const core::CalendarEvent& event : events) {
        if (result.size() == kMostOffers || event.end < now || !hasWords(query, event.summary)) {
            continue;
        }
        const QString when = event.allDay
                                 ? QLocale().toString(event.start.date(), QLocale::ShortFormat)
                                 : QLocale().toString(event.start, QLocale::ShortFormat);
        result.append(
            {.title = event.summary.isEmpty() ? tr("No title") : event.summary.simplified(),
             .details = when,
             .make = [event] {
                 // Without the link of the call: whoever has it can join.
                 QStringList lines{event.summary,
                                   u"Start: "_s + event.start.toString(Qt::ISODate),
                                   u"End: "_s + event.end.toString(Qt::ISODate),
                                   event.location,
                                   event.attendees.join(u", "),
                                   event.notes};
                 lines.removeAll(QString());
                 QString text = lines.join(u'\n');
                 if (!event.link.isEmpty()) {
                     text.remove(event.link);
                 }
                 return core::AiAttachment{
                     .kind = u"event"_s, .title = event.summary, .text = text};
             }});
    }
    return result;
}

QList<Ai::Offer> Launcher::aiOffers(const QString& kind, const QString& query) {
    if (kind == u"note") {
        return noteOffers(query);
    }
    if (kind == u"clip") {
        return clipOffers(query);
    }
    return kind == u"event" ? eventOffers(query) : QList<Ai::Offer>();
}

void Launcher::lookAtScreen(const QString& what) {
    if (what == u"area") {
        emit pictureWanted({}, tr("Area of the screen"));
        return;
    }
    const auto wholeScreen = [this](const QScreen* screen) {
        emit pictureWanted(screen->geometry(), tr("Whole screen"));
    };
    if (!Companion::isRunning()) {
        if (what == u"window") {
            m_ai.takeScreen({}, {},
                            tr("Which window is in front only Daylayer's GNOME extension "
                               "can tell. Ask about an area instead."));
        } else {
            wholeScreen(QGuiApplication::primaryScreen());
        }
        return;
    }
    m_companion.survey([this, what, wholeScreen](const QList<Companion::Window>& windows,
                                                 const auto& /*screens*/) {
        // The one used last, without Daylayer's own.
        const auto front = std::ranges::find_if(windows, [](const Companion::Window& window) {
            return window.here && !window.minimized;
        });
        if (what == u"window") {
            if (front == windows.end()) {
                m_ai.takeScreen({}, {}, tr("No other window is open here."));
            } else {
                emit pictureWanted(front->frame, tr("Window of %1").arg(front->app));
            }
            return;
        }
        const QScreen* screen =
            front == windows.end() ? nullptr : QGuiApplication::screenAt(front->frame.center());
        wholeScreen(screen == nullptr ? QGuiApplication::primaryScreen() : screen);
    });
}

PaletteItem Launcher::aiCommandRow(const core::AiCommand& command, const QString& title,
                                   const QString& text, const QHash<QString, QString>& arguments) {
    PaletteItem row = item({}, title, u"icon:emoji"_s,
                           {{.title = tr("Ask"),
                             .icon = u"play"_s,
                             .run =
                                 [this, command, text, arguments] {
                                     startAiCommand(command, text, arguments);
                                     return QString();
                                 },
                             .after = After::Stay}});
    row.subtitle = m_ai.whereOf(m_ai.commandModel(command));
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
            !m_ai.whereOf(m_ai.commandModel(command)).isEmpty()) {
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
                 if (m_ai.whereOf(m_ai.commandModel(command)).isEmpty()) {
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
