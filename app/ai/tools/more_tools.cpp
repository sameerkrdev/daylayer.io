// SPDX-License-Identifier: GPL-3.0-or-later
// Daylayer's tools for apps, focus time, dictations, the selected text and the screen, and the one
// with which the model asks the user something (AI-193 to AI-195, ADR 0030).
#include "ai/tools/tool_parts.h"
#include "core/focus/focus.h"
#include "dictation/dictation_history.h"
#include "launcher/focus_time.h"
#include "launcher/launch.h"
#include "launcher/sources.h"
#include "preferences.h"

#include <QClipboard>
#include <QGuiApplication>

namespace daylayer::app {

using core::ToolKind;
using namespace parts;

namespace {

constexpr qsizetype kMostApps = 200;
constexpr qsizetype kMostDictations = 20;
constexpr qsizetype kMostOptions = 8;
constexpr qsizetype kMaxOption = 60; // So that a button shows all of it.
constexpr qsizetype kMaxGoal = 200;
constexpr qsizetype kMaxQuestion = 2000;
constexpr qsizetype kMaxSelection = 20'000;

} // namespace

void BuiltInTools::addMoreTools() {
    const QJsonObject none = texts({});
    QJsonObject question = texts({{u"question"_s, u"One short question"_s}});
    QJsonObject fields = question.value(u"properties"_s).toObject();
    fields.insert(
        u"options"_s,
        QJsonObject{
            {u"type"_s, u"array"_s},
            {u"items"_s, QJsonObject{{u"type"_s, u"string"_s}}},
            {u"description"_s,
             u"Up to 8 answers to choose from, of at most 60 characters. The user can also write "
             "another one"_s}});
    question.insert(u"properties"_s, fields);

    // The answer is the user's own words, so the chat stays free of what others wrote.
    add({.name = u"ask_user"_s,
         .group = u"ask"_s,
         .title = tr("Ask you a question"),
         .description =
             u"Asks the user a question and waits for the answer. Use it when you cannot go on "
             "without knowing what the user wants, not to ask for permission: Daylayer does that."_s,
         .parameters = question,
         .kind = ToolKind::Reads,
         .outside = false},
        &BuiltInTools::askUser);
    add({.name = u"list_apps"_s,
         .group = u"apps"_s,
         .title = tr("List the installed apps"),
         .description = u"The apps on this computer: id and name."_s,
         .parameters = texts({{u"words?"_s, u"Words that must be in the name; empty for all"_s}}),
         .kind = ToolKind::Reads},
        &BuiltInTools::listApps);
    add({.name = u"open_app"_s,
         .group = u"apps"_s,
         .title = tr("Open an app"),
         .description = u"Starts one of the installed apps, without a file."_s,
         .parameters = texts({{u"app"_s, u"Its id, as list_apps gives it"_s}}),
         .kind = ToolKind::Runs,
         .outside = false},
        [this](const QJsonObject& arguments) { return openApp(arguments); });
    add({.name = u"focus_state"_s,
         .group = u"focus"_s,
         .title = tr("Look at the focus time"),
         .description = u"Whether the user is in a focus session, and how long it still goes."_s,
         .parameters = none,
         .kind = ToolKind::Reads,
         .outside = false},
        [this](const QJsonObject&) { return focusState(); });
    add({.name = u"start_focus"_s,
         .group = u"focus"_s,
         .title = tr("Start a focus time"),
         .description =
             u"Starts a focus session: notifications are off and the apps the user chose "
             "are blocked."_s,
         .parameters = texts({{u"time"_s, u"Such as \"50\", \"1h 30m\", \"until 16:30\" or "
                                          "\"4x25\" for rounds with breaks"_s},
                              {u"goal?"_s, u"What the user wants to get done"_s}}),
         .kind = ToolKind::Changes,
         .outside = false},
        [this](const QJsonObject& arguments) { return startFocus(arguments); });
    add({.name = u"stop_focus"_s,
         .group = u"focus"_s,
         .title = tr("End the focus time"),
         .description = u"Ends the focus session now."_s,
         .parameters = none,
         .kind = ToolKind::Changes,
         .outside = false},
        [this](const QJsonObject&) { return stopFocus(); });
    add({.name = u"read_dictations"_s,
         .group = u"dictation"_s,
         .title = tr("Search past dictations"),
         .description = u"Texts that the user dictated, the newest first."_s,
         .parameters = texts({{u"words?"_s, u"Words that must be in it; empty for the newest"_s}}),
         .kind = ToolKind::Reads},
        [this](const QJsonObject& arguments) { return readDictations(arguments); });
    add({.name = u"read_selection"_s,
         .group = u"selection"_s,
         .title = tr("Read the selected text"),
         .description = u"The text that is selected now, in any app."_s,
         .parameters = none,
         .kind = ToolKind::Reads},
        [](const QJsonObject&) { return readSelection(); });
    // "Sends", so that nobody can allow it for always (ADR 0030).
    add({.name = u"look_at_screen"_s,
         .group = u"screen"_s,
         .title = tr("Look at the screen"),
         .description = u"Takes one picture of the screen for you to look at."_s,
         .parameters = oneOf(texts({{u"what"_s, u"The window in front, the whole screen, or an "
                                                "area that the user draws"_s}}),
                             u"what"_s, {u"window"_s, u"screen"_s, u"area"_s}),
         .kind = ToolKind::Sends},
        [this](const QJsonObject& arguments) { return lookAtScreen(arguments); });
}

PreparedCall BuiltInTools::askUser(const QJsonObject& arguments) {
    PreparedCall call;
    call.question = textOf(arguments, u"question"_s).left(kMaxQuestion);
    if (call.question.isEmpty()) {
        return problem(u"\"question\" is empty."_s);
    }
    const QJsonArray options = arguments.value(u"options"_s).toArray();
    for (const QJsonValue option : options) {
        const QString text = option.toString().simplified();
        if (text.size() > kMaxOption) {
            return problem(u"An option is longer than 60 characters."_s);
        }
        if (!text.isEmpty() && !call.options.contains(text) && call.options.size() < kMostOptions) {
            call.options.append(text);
        }
    }
    return call;
}

PreparedCall BuiltInTools::listApps(const QJsonObject& arguments) {
    const QString words = textOf(arguments, u"words"_s);
    return now(words, [words] {
        QStringList rows;
        const QList<sources::InstalledEntry> apps = sources::desktopEntries();
        for (const sources::InstalledEntry& app : apps) {
            if (rows.size() < kMostApps && !app.entry.noDisplay && fits(app.entry.name, words)) {
                rows.append(app.id + u": "_s + app.entry.name);
            }
        }
        rows.sort(Qt::CaseInsensitive);
        return rows.join(u'\n');
    });
}

PreparedCall BuiltInTools::openApp(const QJsonObject& arguments) const {
    const QString id = textOf(arguments, u"app"_s);
    const QList<sources::InstalledEntry> apps = sources::desktopEntries();
    const auto app = std::ranges::find(apps, id, &sources::InstalledEntry::id);
    if (app == apps.end() || app->entry.noDisplay) {
        return problem(u"There is no app with this id."_s);
    }
    if (m_sources.focus->blocks(id)) {
        return problem(u"The user blocked this app for the focus time that runs now."_s);
    }
    return change(tr("Start %1").arg(app->entry.name),
                  [id] { return launch::start(sources::appCommand(u"app:"_s + id)); });
}

PreparedCall BuiltInTools::focusState() const {
    return now({}, [this] {
        return m_sources.focus->isOn() ? u"A focus time runs: "_s + m_sources.focus->status()
                                       : u"No focus time runs."_s;
    });
}

PreparedCall BuiltInTools::startFocus(const QJsonObject& arguments) const {
    if (!preferences::extensionOn(u"everyday"_s)) {
        return problem(u"Focus time is off in Daylayer's settings."_s);
    }
    if (m_sources.focus->isOn()) {
        return problem(u"A focus time runs already. It has to end first."_s);
    }
    const QString time = textOf(arguments, u"time"_s).simplified();
    if (!core::isFocusTime(time, QDateTime::currentDateTime())) {
        return problem(u"\"time\" is not a time. Give it as 50, 1h 30m, until 16:30 or 4x25."_s);
    }
    const QString goal = textOf(arguments, u"goal"_s).simplified().left(kMaxGoal);
    const QString typed = goal.isEmpty() ? time : time + u' ' + goal;
    return change(tr("Start a focus time: %1").arg(typed),
                  [this, typed] { return m_sources.focus->start(typed); });
}

PreparedCall BuiltInTools::stopFocus() const {
    if (!m_sources.focus->isOn()) {
        return problem(u"No focus time runs."_s);
    }
    return change(tr("End the focus time now. %1").arg(m_sources.focus->status()), [this] {
        m_sources.focus->finish(true);
        return QString();
    });
}

PreparedCall BuiltInTools::readDictations(const QJsonObject& arguments) const {
    // Without a history the last text is still in memory, and is not for the AI.
    if (!preferences::dictationHistory()) {
        return problem(u"The user keeps no history of dictations."_s);
    }
    const QString words = textOf(arguments, u"words"_s);
    return now(words, [this, words] {
        QStringList rows;
        for (const DictationHistory::Entry& entry : m_sources.dictations->entries()) {
            if (rows.size() < kMostDictations && fits(entry.text, words)) {
                rows.append(u"[%1]\n%2"_s.arg(timeText(entry.when), entry.text));
            }
        }
        return rows.join(u"\n\n"_s);
    });
}

PreparedCall BuiltInTools::readSelection() {
    return now({}, [] {
        const QClipboard* clipboard = QGuiApplication::clipboard();
        return clipboard->supportsSelection()
                   ? clipboard->text(QClipboard::Selection).left(kMaxSelection)
                   : QString();
    });
}

PreparedCall BuiltInTools::lookAtScreen(const QJsonObject& arguments) const {
    const QString what = textOf(arguments, u"what"_s);
    QString effect;
    if (what == u"window") {
        effect = tr("Takes a picture of the window in front and gives it to the model");
    } else if (what == u"screen") {
        effect = tr("Takes a picture of the whole screen and gives it to the model");
    } else if (what == u"area") {
        effect = tr("Lets you draw an area of the screen and gives a picture of it to the model");
    }
    if (effect.isEmpty() || !m_sources.look) {
        return problem(u"\"what\" has to be window, screen or area."_s);
    }
    const auto pictures = std::make_shared<QList<QByteArray>>();
    return {.problem = {},
            .effect = effect,
            .run =
                [this, what, pictures](const PreparedCall::Done& done) {
                    m_sources.look(what, [pictures, done](const QByteArray& picture,
                                                          const QString& failed) {
                        if (picture.isEmpty()) {
                            done(failed.isEmpty() ? u"The user gave no picture."_s : failed, false);
                            return;
                        }
                        pictures->append(picture);
                        done(u"The picture comes with the next message."_s, true);
                    });
                },
            .pictures = pictures};
}

} // namespace daylayer::app
