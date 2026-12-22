// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/tools/tool_settings.h"

#include <QObject>
#include <QString>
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
    // [{id, name, prompt, model, where, on, tools, kind, once, hours, at, days, next}], `next`
    // being when it runs, to show.
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)

public:
    // Says where a model's text goes.
    using Where = std::function<QString(const QString& model)>;
    Automations(AiTools& tools, Where where, QObject* parent = nullptr);

    [[nodiscard]] QVariantList entries() const;
    // As in `entries`; an empty id makes one. A problem, or nothing.
    Q_INVOKABLE QString save(const QVariantMap& entry);
    Q_INVOKABLE void remove(const QString& id);
    Q_INVOKABLE void setOn(const QString& id, bool on);
    Q_INVOKABLE void runNow(const QString& id);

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
    Where m_where;
    QTimer m_tick;
};

} // namespace daylayer::app
