// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ai/answer.h"
#include "core/ai/tools/manual.h"
#include "core/ai/tools/skill.h"
#include "core/ai/tools/tool.h"
#include "core/ai/tools/tool_settings.h"

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThreadPool>

#include <atomic>
#include <functional>
#include <memory>

namespace daylayer::core {
class PaletteStore;
}

namespace daylayer::app {

class Calendar;
class ClipboardHistory;
class Companion;
class DictationHistory;
class FocusTime;
class Notes;
class Reminders;

// Where Daylayer's own tools get what they show.
struct ToolSources {
    core::PaletteStore* store = nullptr;
    ClipboardHistory* history = nullptr;
    Notes* notes = nullptr;
    Calendar* calendar = nullptr;
    Reminders* reminders = nullptr;
    Companion* companion = nullptr;
    FocusTime* focus = nullptr;
    DictationHistory* dictations = nullptr;
    // Takes a picture as "Ask AI about the screen" does: "area", "window" or "screen". `done` gets
    // the picture, or why there is none.
    using Seen = std::function<void(const QByteArray& picture, const QString& problem)>;
    std::function<void(const QString& what, const Seen& done)> look{};
};

// A call that was read and checked, but not made yet. `effect` says what it will do, and run()
// does just that: both come from the same reading of the arguments (ADR 0026).
struct PreparedCall {
    using Done = std::function<void(const QString& text, bool ok)>;
    QString problem; // Why it cannot be made; for the model.
    QString effect;
    std::function<void(const Done&)> run;
    // For the model as well, once run() is done; none for most.
    std::shared_ptr<QList<QByteArray>> pictures{};
    // A question for the user in place of a run, and answers to choose from (AI-193).
    QString question{};
    QStringList options{};
};

// Daylayer's own tools (AI-118 to AI-127, AI-133, AI-136, AI-193 to AI-195). None deletes, runs a
// command or closes a window; an app that is installed starts only when the user allows it.
class BuiltInTools : public QObject {
    Q_OBJECT

public:
    explicit BuiltInTools(core::ToolSettings& settings, QObject* parent = nullptr);
    ~BuiltInTools() override;
    Q_DISABLE_COPY_MOVE(BuiltInTools)

    void setSources(const ToolSources& sources) { m_sources = sources; }
    // All of them, whether they are on or not.
    [[nodiscard]] const QList<core::AiTool>& tools() const { return m_tools; }
    [[nodiscard]] PreparedCall prepare(const core::AiTool& tool, const QJsonObject& arguments);
    // The skills that are on.
    [[nodiscard]] QList<core::Skill> skills() const;

private:
    [[nodiscard]] static PreparedCall calculate(const QJsonObject& arguments);
    [[nodiscard]] PreparedCall findClips(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall findFiles(const QJsonObject& arguments);
    [[nodiscard]] PreparedCall readFile(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall findNotes(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall readNote(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall addNote(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall findSnippets(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall addSnippet(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall findLinks(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall openLink(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall listEvents(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall addEvent(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall listReminders(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall addReminder(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall listWindows(const QJsonObject& arguments);
    [[nodiscard]] PreparedCall placeWindow(const QJsonObject& arguments) const;
    [[nodiscard]] static PreparedCall changeSetting(const QJsonObject& arguments);
    [[nodiscard]] PreparedCall searchManual(const QJsonObject& arguments);
    void askSearch(const core::SearchRequest& wanted, const QString& key,
                   const PreparedCall::Done& done);
    [[nodiscard]] PreparedCall searchWeb(const QJsonObject& arguments);
    [[nodiscard]] PreparedCall readSkill(const QJsonObject& arguments) const;
    // In more_tools.cpp.
    void addMoreTools();
    [[nodiscard]] static PreparedCall askUser(const QJsonObject& arguments);
    [[nodiscard]] static PreparedCall listApps(const QJsonObject& arguments);
    [[nodiscard]] PreparedCall openApp(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall focusState() const;
    [[nodiscard]] PreparedCall startFocus(const QJsonObject& arguments) const;
    [[nodiscard]] PreparedCall stopFocus() const;
    [[nodiscard]] PreparedCall readDictations(const QJsonObject& arguments) const;
    [[nodiscard]] static PreparedCall readSelection();
    [[nodiscard]] PreparedCall lookAtScreen(const QJsonObject& arguments) const;
    void add(const core::AiTool& tool, const std::function<PreparedCall(const QJsonObject&)>& make);

    core::ToolSettings& m_settings;
    ToolSources m_sources;
    QList<core::AiTool> m_tools;
    QHash<QString, std::function<PreparedCall(const QJsonObject&)>> m_make;
    QList<core::ManualPage> m_manual;
    QHash<uint, QString> m_windows; // Their names, as list_windows gave them last.
    AiNetwork m_network;
    std::atomic<bool> m_stop = false;
    QThreadPool m_threads; // Last: waits for the threads before the rest goes.
};

} // namespace daylayer::app
