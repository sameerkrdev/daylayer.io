// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/tools/tool_settings.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <functional>

namespace daylayer::app {

class AiTools;

// Prompts on a schedule, while Daylayer runs (AI-135, ADR 0027). What was missed is one run.
class Automations : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(AutomationsBackend)
    QML_UNCREATABLE("Created in C++")
    // [{id, name, prompt, model, where, on, tools, kind, once, hours, at, days, cron, chat, next}],
    // `next` being when it runs, to show.
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)

public:
    struct Host {
        // Says where its text goes.
        std::function<QString(const core::Automation&)> where;
        // Whether the chat that it goes on in has something else to do; then it waits (AI-197).
        std::function<bool(const core::Automation&)> busy;
    };
    Automations(AiTools& tools, Host host, QObject* parent = nullptr);

    [[nodiscard]] QVariantList entries() const;
    // As in `entries`; an empty id makes one. A problem, or nothing.
    Q_INVOKABLE QString save(const QVariantMap& entry);
    Q_INVOKABLE void remove(const QString& id);
    Q_INVOKABLE void setOn(const QString& id, bool on);
    Q_INVOKABLE void runNow(const QString& id);
    // The next three times of a cron expression in words; none when it is not one, or never comes.
    Q_INVOKABLE [[nodiscard]] static QStringList nextTimes(const QString& cron);
    // Where the text goes with this model, or in this chat.
    Q_INVOKABLE [[nodiscard]] QString whereFor(const QString& model, const QString& chat) const;

signals:
    void changed();
    // Time for this one. Its text may go only where the user agreed to.
    void due(const daylayer::core::Automation& automation);

private:
    void look();
    void run(core::Automation automation);
    // Ticks only while there is something to wait for.
    void watch();

    AiTools& m_tools;
    Host m_host;
    QStringList m_wanted; // By "run now", and not begun yet.
    QTimer m_tick;
};

} // namespace daylayer::app
