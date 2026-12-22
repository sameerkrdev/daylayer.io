// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/system/diagnostics.h"

#include <QList>
#include <QObject>
#include <QVariantList>
#include <QtQmlIntegration>

namespace daylayer::app {

// What a bug report needs to know about this computer (SYS-080): versions, the session, what the
// desktop offers and which optional programs are there. It is collected when the page opens, shown
// before it is copied, and sent nowhere. No paths, file names, texts or settings but which
// features are on.
class Diagnostics : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // [{section, name, value}]
    Q_PROPERTY(QVariantList facts READ facts NOTIFY changed)

public:
    explicit Diagnostics(QObject* parent = nullptr) : QObject(parent) {}

    [[nodiscard]] QVariantList facts() const;
    // Collects them anew; what the desktop answers comes a moment later.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void copy() const;

signals:
    void changed();

private:
    void add(const QString& section, const QString& name, const QString& value);
    void askPortals();
    void askCompanion();
    // Fills in a line that is there already.
    void answer(const QString& name, const QString& value);

    QList<core::Fact> m_facts;
    int m_round = 0; // Answers to an earlier refresh() are left out.
};

} // namespace daylayer::app
