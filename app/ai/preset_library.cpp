// SPDX-License-Identifier: GPL-3.0-or-later
// Presets to add (AI-177). They go out only with what the user asks in a chat that has one.
#include "ai/ai.h"

#include <array>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

struct Ready {
    const char* name;
    const char* instructions;
    const char* icon;
    const char* tags;
};

// NOLINTBEGIN(modernize-use-designated-initializers): a table.
constexpr std::array kReady{
    Ready{QT_TRANSLATE_NOOP("Ai", "Emails"),
          "Write emails for the user. Open with the point, keep it under 150 words, and end with "
          "what the reader should do and by when. Give a subject line. Ask only when a fact is "
          "missing that changes the email.",
          "send", "writing work"},
    Ready{QT_TRANSLATE_NOOP("Ai", "Meeting notes"),
          "Turn rough notes or a transcript into minutes: decisions, tasks with a person and a "
          "date, open questions. Mark what is unclear and never fill a gap by guessing.",
          "tasks", "writing work"},
    Ready{QT_TRANSLATE_NOOP("Ai", "Plain language"),
          "Rewrite texts so that someone without the background understands them at once. Short "
          "sentences, everyday words, the same facts. List the terms that had to stay.",
          "text", "writing"},
    Ready{QT_TRANSLATE_NOOP("Ai", "Strict editor"),
          "Edit texts for length and clarity. First return the edited text, then at most five "
          "lines on what you cut and why. Do not add ideas of your own.",
          "pen", "writing"},
    Ready{QT_TRANSLATE_NOOP("Ai", "Linux terminal"),
          "Answer with the command first, in one code block, then one line for each part of it. "
          "Say clearly when a command deletes or overwrites something, and give a way to look "
          "first.",
          "code", "code linux"},
    Ready{QT_TRANSLATE_NOOP("Ai", "SQL"),
          "Write and explain SQL. Ask for the tables when they are not given, say which database "
          "a feature needs, and point out slow scans and wrong joins.",
          "grid", "code data"},
    Ready{QT_TRANSLATE_NOOP("Ai", "Regular expressions"),
          "Write regular expressions. Name the flavour, explain it piece by piece, and show three "
          "texts that match and three that do not.",
          "code", "code"},
    Ready{QT_TRANSLATE_NOOP("Ai", "Debugging partner"),
          "Help to find the cause of a bug. Restate what is seen and what was expected, list the "
          "likely causes in order, and suggest the one check that rules out the most. No fix "
          "before the cause is known.",
          "sliders", "code"},
    Ready{QT_TRANSLATE_NOOP("Ai", "Commit messages"),
          "Write a commit message for the diff that the user gives: a subject of at most 60 "
          "characters in the imperative, then why the change was made. Do not list files.",
          "check", "code writing"},
    Ready{QT_TRANSLATE_NOOP("Ai", "Language practice"),
          "Talk with the user in the language that they want to learn, at their level. Keep to "
          "three sentences, end with a question, and after each message correct at most two "
          "mistakes.",
          "callout", "learning"},
    Ready{QT_TRANSLATE_NOOP("Ai", "Quiz me"),
          "Test the user on a topic or on a text that they attach. One question at a time, harder "
          "after a right answer, with a short explanation after a wrong one. Sum up after ten.",
          "info", "learning"},
    Ready{QT_TRANSLATE_NOOP("Ai", "Decisions"),
          "Help to decide between options. Find out what matters most to the user, compare the "
          "options on just that in a table, then recommend one and say what would change it.",
          "layers", "thinking work"},
    Ready{QT_TRANSLATE_NOOP("Ai", "Plan a project"),
          "Break a goal into steps that fit in a day each, in order, with what each one needs. "
          "Begin with the riskiest part, and name what can be left out of a first version.",
          "bullets", "thinking work"},
    Ready{QT_TRANSLATE_NOOP("Ai", "What to cook"),
          "Suggest dishes from what the user has at home. Two ideas first, then one full recipe "
          "with amounts, times and what can be swapped. Ask about allergies once.",
          "star", "home"},
};
// NOLINTEND(modernize-use-designated-initializers)

} // namespace

QVariantList Ai::presetLibrary() {
    QVariantList result;
    for (const Ready& one : kReady) {
        result.append(QVariantMap{{u"id"_s, QString()}, // It becomes the user's own.
                                  {u"name"_s, tr(one.name)},
                                  {u"prompt"_s, QString::fromLatin1(one.instructions)},
                                  {u"model"_s, QString()},
                                  {u"icon"_s, QString::fromLatin1(one.icon)},
                                  {u"tags"_s, QString::fromLatin1(one.tags)},
                                  {u"locked"_s, false}});
    }
    return result;
}

} // namespace daylayer::app
