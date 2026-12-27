// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QtQmlIntegration>

class QJSEngine;
class QQmlEngine;

namespace daylayer::app {

class ClipboardHistory;

// The key of the encrypted clipboard history (ADR 0031, CLP-072 to CLP-074). It is made once, and
// is in the desktop's keyring and in memory only. Without it the history goes on in memory, and
// this says so.
class ClipboardVault : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // What is wrong, for the settings; empty while the history is saved or not kept.
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    // Whether the history on the disk cannot be read for good, so that only a new one helps.
    Q_PROPERTY(bool lost READ lost NOTIFY changed)

public:
    explicit ClipboardVault(ClipboardHistory* history, QObject* parent = nullptr);
    static ClipboardVault* create(QQmlEngine* engine, QJSEngine* scripts);

    [[nodiscard]] QString problem() const { return m_problem; }
    [[nodiscard]] bool lost() const { return m_lost; }

    // Asks the keyring if the history needs its key and was not refused before.
    Q_INVOKABLE void check();
    Q_INVOKABLE void tryAgain();
    // Puts the history that cannot be read aside, and starts a new one with a new key.
    Q_INVOKABLE void startAnew();
    Q_INVOKABLE void forgetAll();

signals:
    void changed();
    // The history has the clips that were kept.
    void opened();

private:
    void useKey(const QString& stored);
    void makeKey();
    void say(const QString& problem, bool lost = false);

    ClipboardHistory* m_history; // None in the recording toolbar's process.
    QString m_problem;
    bool m_lost = false;
    bool m_asking = false;
};

} // namespace daylayer::app
